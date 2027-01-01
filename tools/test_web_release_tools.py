"""Check the web flasher release tools without a network: deploy planning, the P4 carry-over,
release validation and the site builder's file encodings."""
from email.message import Message
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch
import ast
import hashlib
import importlib.util
import json
import re
import shutil
import subprocess
import sys
import tempfile
import types
import unittest
import zipfile

import deploy_web_flasher as deploy
import fetch_p4_knob_carryover as carry
import preview_web_flasher as preview

with patch.dict(sys.modules, {} if importlib.util.find_spec("markdown") else {"markdown": types.ModuleType("markdown")}):
    import build_static_site as site  # renders guides with Markdown; these checks never get there

TOOLS = Path(__file__).resolve().parent
PROFILES = "export const boardProfiles=Object.freeze({\n%s});\nexport function supportsBadge(board){return !!boardProfiles[board];}\n"
HEADERS = "/firmware/*\n  Cache-Control: no-store\n\n/*.js\n  Cache-Control: no-cache\n\n/*\n  X-Content-Type-Options: nosniff\n"


def profiles(*boards):
    return PROFILES % "".join("  %s:{name:'%s',storage:'x',nested:{a:1}},\n" % (board, board) for board in boards)


class Pages:
    """A live site that behaves like Cloudflare Pages: _headers and _redirects are settings, not files; name.html
    answers 308 to name; header rules apply to the address asked for, a redirect included."""

    def __init__(self, folder):
        self.folder = folder

    @property
    def files(self):  # read on every request, so a test can change the live site in between
        return {path.relative_to(self.folder).as_posix(): path.read_bytes() for path in self.folder.rglob("*") if path.is_file()}

    def headers(self, path):
        headers, pattern = Message(), None
        for line in self.files.get("_headers", b"").decode().splitlines():
            if line and not line[0].isspace():
                pattern = re.compile(re.escape(line.strip()).replace(r"\*", ".*"))
            elif line.strip() and not line.strip().startswith("!") and pattern.fullmatch("/" + path):
                key, value = (part.strip() for part in line.split(":", 1))
                headers[key] = value
        return headers

    def serve(self, path):
        if path == "index.html" or path.endswith(".html"):
            return b"", 308, "/" + path[:-10 if path.endswith("index.html") else -5]
        name = path + "index.html" if path == "" or path.endswith("/") else path + ".html" if path + ".html" in self.files else path
        if name.split("/")[0] in ("_headers", "_redirects") or name not in self.files:
            return None, 404, None
        return self.files[name], 200, None

    def __call__(self, base, path, follow=True):
        rules = {words[0]: words[1:] for words in (line.split() for line in self.files.get("_redirects", b"").decode().splitlines()) if len(words) > 1}
        rule = rules.get("/" + path)
        if rule and rule[1:] == ["200"]:
            data, status, location = self.serve(rule[0].lstrip("/"))
        elif rule:
            data, status, location = b"", int((rule[1:] or ["302"])[0]), rule[0]
        else:
            data, status, location = self.serve(path)
        if location and follow:
            return self(base, location.lstrip("/"))
        headers = self.headers(path)
        if location:
            headers["Location"] = location
        return data, headers, status


class DeployPlanTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)
        self.site = self.root / "site"
        for name, data in {"index.html": "<p>flasher</p>", "app.js": "app", "404.html": "missing",
                           "board-profiles.js": profiles("waveshare", "m5dial"), "_headers": HEADERS,
                           "_redirects": "/companion /index.html 200\n", "guides/A.html": "guide",
                           "firmware/waveshare/factory.json": "{}", "firmware/waveshare/update.json": "{}"}.items():
            (self.site / name).parent.mkdir(parents=True, exist_ok=True)
            (self.site / name).write_text(data, encoding="utf-8")
        self.live = self.root / "live"
        shutil.copytree(self.site, self.live)
        self.patches = [patch.object(deploy, "SITE", str(self.site)), patch.object(deploy, "PLAN", str(self.root / "plan.json")),
                        patch.object(deploy, "LOG", str(self.root / "log.txt")), patch.object(deploy, "CONFIRMED", str(self.root / "confirmed.json"))]
        for item in self.patches:
            item.start()

    def tearDown(self):
        for item in self.patches:
            item.stop()
        self.temporary.cleanup()

    def prepare(self, *drop):
        with patch.object(deploy, "fetch_live", side_effect=Pages(self.live)), patch("builtins.print"):
            try:
                deploy.prepare(SimpleNamespace(site_url="https://live.test/", drop_board=list(drop)))
            except SystemExit:
                return None, (self.root / "log.txt").read_text(encoding="utf-8")
        return json.loads((self.root / "plan.json").read_text(encoding="utf-8")), (self.root / "log.txt").read_text(encoding="utf-8")

    def confirm_live(self):
        """As after an upload of the live site from this folder whose read-back succeeded."""
        with patch("builtins.print"):
            deploy.confirm(deploy.Log(deploy.LOG), {"version": "1", "commit": "", "files": deploy.site_files(str(self.live))}, "https://live.test/")

    def read_back(self, plan, attempts=1):
        sleeps = patch.object(deploy.time, "sleep", side_effect=AssertionError) if attempts == 1 else patch.object(deploy.time, "sleep")
        with patch.object(deploy, "fetch_live", side_effect=Pages(self.live)), sleeps, patch("builtins.print"):
            return deploy.read_back(deploy.Log(deploy.LOG), plan, "https://live.test/")

    def edit(self, name, text, folder=None):
        (folder or self.site).joinpath(name).write_text(text, encoding="utf-8")

    def test_pages_settings_files_are_never_compared_as_files(self):
        for path in ("_headers", "_redirects", "_routes.json", "_worker.js", "functions/api.js", "a/.DS_Store", "node_modules/x.js", ".git/HEAD"):
            self.assertFalse(deploy.served(path), path)
        for path in ("", "app.js", "guides/_headers", "firmware/waveshare/factory.json"):
            self.assertTrue(deploy.served(path), path)

    def test_log_releases_the_file_between_messages(self):
        log = deploy.Log(deploy.LOG)
        with patch("builtins.print"):
            log("first message\nprivate@example.test")
            moved = self.root / "previous-log.txt"
            Path(deploy.LOG).rename(moved)
            log("second message")
        first = moved.read_text(encoding="utf-8")
        self.assertIn("first message", first)
        self.assertNotIn("private@example.test", first)
        self.assertIn("(e-mail left out)", first)
        self.assertNotIn("second message", first)
        self.assertIn("second message", Path(deploy.LOG).read_text(encoding="utf-8"))

    def test_mosaico_package_keeps_cross_origin_installer_access(self):
        # The separate GitHub Pages installer fetches this complete package
        # from the companion site. Its JSON and checked image bytes need CORS.
        self.edit("_headers", (TOOLS.parent / "web/_headers").read_text(encoding="utf-8"))
        for name in ("release.json", "build-info.json", "factory.json", "SHA256SUMS.txt",
                     "bootloader.bin", "partitions.bin", "boot_app0.bin", "firmware.bin", "littlefs.bin"):
            headers = Pages(self.site).headers("betas/esp-mosaico-v1.2/" + name)
            self.assertEqual(headers["Access-Control-Allow-Origin"], "*", name)
            self.assertEqual(headers["Cache-Control"], "no-store", name)
        self.assertEqual(Pages(self.site).headers("mosaico.html")["Cache-Control"], "no-store")

    def test_identical_site_has_nothing_to_upload_once_an_upload_is_confirmed(self):
        plan, log = self.prepare()  # nothing tells whether a rule or file was removed since the live upload
        self.assertIsNotNone(plan, log)
        self.assertIn("No upload confirmed from this folder matches the live site", log)
        self.assertIn("These differ from the live site: _headers, _redirects", log)
        self.assertTrue(self.read_back(plan))
        self.confirm_live()
        plan, log = self.prepare()
        self.assertIsNone(plan)
        self.assertIn("DEPLOY STOPPED: the live site already serves this build; there is nothing to upload.", log)

    def test_upload_records_the_confirmed_site(self):
        (self.site / "guides/A.html").write_text("corrected guide", encoding="utf-8")
        plan, log = self.prepare()
        self.assertIsNotNone(plan, log)
        def deployed(*_):  # Wrangler: the whole site goes live
            shutil.rmtree(self.live)
            shutil.copytree(self.site, self.live)
        with patch.object(deploy, "fetch_live", side_effect=Pages(self.live)), patch.object(deploy.time, "sleep", side_effect=AssertionError), \
                patch.object(deploy, "check_node"), patch.object(deploy, "sign_in"), patch.object(deploy, "find_account", return_value=None), \
                patch.object(deploy, "deploy", side_effect=deployed), patch.object(deploy, "remove_leftovers"), patch("builtins.print"):
            deploy.upload(SimpleNamespace(site_url=None, sign_in_again=False))
        log = (self.root / "log.txt").read_text(encoding="utf-8")
        self.assertIn("DEPLOY OK", log)
        self.assertEqual(json.loads((self.root / "confirmed.json").read_text(encoding="utf-8"))["files"], plan["files"])
        plan, log = self.prepare()
        self.assertIsNone(plan)
        self.assertIn("there is nothing to upload", log)

    def test_corrected_guide_is_planned_and_read_back_without_settings_files(self):
        self.confirm_live()
        (self.site / "guides/A.html").write_text("corrected guide", encoding="utf-8")
        plan, log = self.prepare()
        self.assertIn("guides/A.html", plan["checks"])
        self.assertFalse([path for path in plan["checks"] if not deploy.served(path)])
        self.assertIn("These differ from the live site: guides/A.html\n", log)
        self.assertFalse(self.read_back(plan, attempts=12))
        shutil.copy(self.site / "guides/A.html", self.live / "guides/A.html")  # the upload went live
        self.assertTrue(self.read_back(plan))

    def test_changed_header_or_redirect_rule_is_an_upload_and_read_back(self):
        self.confirm_live()
        for name, extra, shown in (("_headers", "\n/guides/*\n  Cache-Control: no-cache\n", "_headers: Cache-Control: no-cache is not live yet on /guides/A"),
                                   ("_headers", "\n/*.html\n  X-Page: 1\n", "_headers: X-Page: 1 is not live yet on /index.html"),
                                   ("_redirects", "/old /app.js 301\n", "_redirects: /old /app.js 301 is not live yet"),
                                   ("_redirects", "/companion /index.html 301\n", "_redirects: /companion /index.html 301 is not live yet")):
            with self.subTest(extra):
                old = (self.live / name).read_text(encoding="utf-8")
                self.edit(name, (old if name == "_headers" else "") + extra)
                try:
                    plan, log = self.prepare()
                    self.assertIsNotNone(plan, log)
                    self.assertIn(shown, log)
                    self.assertIn("These differ from the live site: %s\n" % name, log)
                    self.assertFalse([path for path in plan["checks"] if not deploy.served(path)])
                    self.assertFalse(self.read_back(plan, attempts=12))  # the old rules are still live
                    shutil.copy(self.site / name, self.live / name)  # the upload went live
                    self.assertTrue(self.read_back(plan))
                finally:
                    self.edit(name, old)
                    self.edit(name, old, self.live)

    def test_removed_or_detached_rule_is_still_an_upload(self):
        # Pages shows no trace of a rule that is gone, so the last confirmed upload is what tells.
        self.edit("_redirects", "/companion /index.html 200\n/old /app.js 301\n", self.live)
        self.edit("_redirects", "/companion /index.html 200\n/old /app.js 301\n")
        self.confirm_live()
        self.assertIsNone(self.prepare()[0])
        for name, text in (("_headers", HEADERS.replace("/*.js\n  Cache-Control: no-cache\n\n", "")),
                           ("_headers", HEADERS + "\n/app.js\n  ! Cache-Control\n"),
                           ("_redirects", "/companion /index.html 200\n"),
                           ("_redirects", "/companion /index.html 200\n/old /app.js 302\n")):
            with self.subTest(text):
                old = (self.site / name).read_text(encoding="utf-8")
                self.edit(name, text)
                try:
                    plan, log = self.prepare()
                    self.assertIsNotNone(plan, log)
                    self.assertIn("%s differs from the last confirmed upload" % name, log)
                    self.assertIn("These differ from the live site: %s" % name, log)
                finally:
                    self.edit(name, old)

    def test_left_out_file_that_is_still_live_is_an_upload_and_read_back_as_gone(self):
        self.confirm_live()
        (self.site / "guides/A.html").unlink()
        plan, log = self.prepare()
        self.assertIsNotNone(plan, log)
        self.assertIn("guides/A.html is still live, but the new site leaves it out.", log)
        self.assertIsNone(plan["checks"]["guides/A.html"])
        self.assertFalse(self.read_back(plan, attempts=12))
        (self.live / "guides/A.html").unlink()  # the upload went live
        self.assertTrue(self.read_back(plan))

    def test_settings_checks_read_each_rule_where_it_applies(self):
        self.edit("_headers", HEADERS + "/index.html\n  X-Front: 1\n\n/*.html\n  X-Page: 1\n\n/:lang/*\n  X-Lang: 1\n")
        self.edit("_redirects", "/companion /index.html 200\n/old /app.js 301\n/x/* /app.js 302\n/y /guides/A 200\n# /z /app.js\n")
        files = deploy.site_files(str(self.site))
        checks = deploy.settings_checks(files)
        self.assertIn(["header", "index.html", "X-Front", "1"], checks)  # answered with 308 to /, read there
        self.assertIn(["header", "index.html", "X-Page", "1"], checks)
        self.assertIn(["redirect", "companion", 200, files["index.html"][1]], checks)
        self.assertIn(["redirect", "old", 301, "/app.js"], checks)
        self.assertIn(["redirect", "y", 200, files["guides/A.html"][1]], checks)
        self.assertFalse([check for check in checks if "X-Lang" in check or check[1] in ("x/*", "z")])
        shutil.copy(self.site / "_headers", self.live / "_headers")
        shutil.copy(self.site / "_redirects", self.live / "_redirects")
        with patch.object(deploy, "fetch_live", side_effect=Pages(self.live)):
            self.assertEqual([deploy.setting_problem("https://live.test/", tuple(check)) for check in checks], [None] * len(checks))

    def test_live_boards_cannot_be_dropped_silently(self):
        (self.live / "board-profiles.js").write_text(profiles("waveshare", "m5dial", "chain_captain", "esp_mosaico"), encoding="utf-8")
        self.assertEqual(deploy.board_ids(profiles("waveshare", "chain_captain")), {"waveshare", "chain_captain"})
        plan, log = self.prepare()
        self.assertIsNone(plan)
        self.assertIn("the new site no longer offers chain_captain, esp_mosaico, which the live site offers", log)
        plan, log = self.prepare("chain_captain")
        self.assertIsNone(plan)
        self.assertIn("no longer offers esp_mosaico,", log)
        plan, log = self.prepare("chain_captain", "esp_mosaico")
        self.assertIsNotNone(plan, log)
        self.assertIn("Withdrawn on purpose: esp_mosaico", log)

    def test_unreadable_live_board_list_stops(self):
        (self.live / "board-profiles.js").write_text("export const boards=[];\n", encoding="utf-8")
        plan, log = self.prepare()
        self.assertIsNone(plan)
        self.assertIn("could not read the board list in the live board-profiles.js", log)


class CarryOverTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.target = Path(self.temporary.name) / "waveshare_p4_knob"
        self.images = {"bootloader.bin": b"boot", "firmware.bin": b"app"}
        self.sums = "".join("%s  %s\n" % (hashlib.sha256(data).hexdigest(), name) for name, data in self.images.items()).encode()
        self.live = dict(self.images, **{"SHA256SUMS.txt": self.sums})
        for name, parts in (("factory.json", ["bootloader.bin", "firmware.bin"]), ("update.json", ["firmware.bin"]), ("update-app1.json", ["firmware.bin"])):
            self.live[name] = self.manifest(parts)

    def tearDown(self):
        self.temporary.cleanup()

    def manifest(self, parts, version="0.14.8"):
        return json.dumps({"name": "Dragon Detector \u2014 P4", "version": version, "builds": [{"parts": [{"path": p, "offset": 0} for p in parts]}]},
                          ensure_ascii=False).encode("utf-8")

    def run_carry(self):
        pins = {name: hashlib.sha256(self.live[name]).hexdigest() for name in carry.MANIFESTS}
        self.fetched = []
        with patch.object(carry, "TARGET", self.target), patch.object(carry, "SUMS_SHA256", hashlib.sha256(self.sums).hexdigest()), \
                patch.object(carry, "MANIFESTS", pins), patch("builtins.print"), \
                patch.object(carry, "fetch", side_effect=lambda name: self.fetched.append(name) or self.served.get(name, self.live[name])):
            carry.main()

    def test_copies_every_package_file_and_replaces_stale_manifests(self):
        self.target.mkdir()
        (self.target / "factory.json").write_bytes(self.manifest(["bootloader.bin", "firmware.bin"], "0.14.12"))
        (self.target / "update.json").write_bytes(self.live["update.json"])
        self.served = {}
        self.run_carry()
        self.assertEqual({path.name: path.read_bytes() for path in self.target.iterdir()}, self.live)
        self.assertNotIn("update.json", self.fetched)  # already present and correct

    def test_manifest_pins_are_the_published_manifests(self):
        # tests/p4-knob-carryover.test.js runs the browser's install checks on these same files.
        for name, digest in carry.MANIFESTS.items():
            fixture = TOOLS.parent / "tests/fixtures" / ("waveshare-p4-knob-0.14.8-" + name)
            self.assertEqual(hashlib.sha256(fixture.read_bytes()).hexdigest(), digest, name)
            self.assertEqual(json.loads(fixture.read_text(encoding="utf-8"))["version"], carry.VERSION)

    def test_refuses_files_outside_the_package_and_wrong_manifests(self):
        offset = json.loads(self.live["factory.json"])
        offset["builds"][0]["parts"][1]["offset"] = 0x20000
        cases = [("extra file", "notes.txt", None, "not part of the 0.14.8 package"),
                 ("other version", None, ("update-app1.json", self.manifest(["firmware.bin"], "0.14.12")), "update-app1.json does not match its pinned SHA-256"),
                 ("unlisted part", None, ("update.json", self.manifest(["other.bin"])), "update.json does not match its pinned SHA-256"),
                 ("other offset", None, ("factory.json", json.dumps(offset, ensure_ascii=False).encode()), "factory.json does not match its pinned SHA-256"),
                 ("changed image", None, ("firmware.bin", b"other app"), "firmware.bin does not match SHA256SUMS.txt")]
        for label, extra, replaced, message in cases:
            with self.subTest(label):
                shutil.rmtree(self.target, ignore_errors=True)
                self.target.mkdir()
                if extra:
                    (self.target / extra).write_bytes(b"x")
                self.served = dict([replaced]) if replaced else {}
                with self.assertRaisesRegex(SystemExit, message):
                    self.run_carry()
                self.assertEqual(sorted(path.name for path in self.target.iterdir()), [extra] if extra else [])


class ReleaseValidationTests(unittest.TestCase):
    """Run validate_release.py in a small stand-in repository; it stops at the missing firmware after the token check."""

    def run_validate(self, pages):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            files = {"firmware/include/dragon_version.h": '#define DRAGON_VERSION "9.9.9"\n',
                     "README.md": "[Latest release](docs/RELEASE-9.9.9.md)\n", "CREDITS.md": "",
                     "docs/RELEASE-9.9.9.md": "# 9.9.9\n", "docs/HOSTING-STATUS.md": "RELEASE-9.9.9.md\n",
                     "web/app.js": "import './serial.js?v=9.9.9';\n", **pages}
            for name, text in files.items():
                (root / name).parent.mkdir(parents=True, exist_ok=True)
                (root / name).write_text(text, encoding="utf-8")
            (root / "tools").mkdir()
            for name in ("validate_release.py", "fetch_github_release.py", "build_release.py", "fetch_p4_knob_carryover.py", "flash_budget.py"):
                shutil.copy(TOOLS / name, root / "tools" / name)
            return subprocess.run([sys.executable, str(root / "tools/validate_release.py"), "--firmware-dir", str(root / "none")],
                                  capture_output=True, text=True, cwd=root).stderr

    def test_every_page_and_versioned_stylesheet_token_is_checked(self):
        good = {"web/index.html": '<link href="style.css?v=valleytech-studio-1"><link href="theme-studio.css?v=9.9.9"><script src="app.js?v=9.9.9">',
                "web/captures.html": '<link href="captures.css?v=9.9.9"><script type="module" src="capture-page.js?v=9.9.9"></script>'}
        output = self.run_validate(good)
        self.assertNotIn("cache token", output)
        self.assertIn("FileNotFoundError", output)  # it went on to the firmware packages
        for page, old, new in (("web/captures.html", "capture-page.js?v=9.9.9", "capture-page.js?v=9.9.8"),
                               ("web/captures.html", "captures.css?v=9.9.9", "captures.css?v=9.9.8"),
                               ("web/index.html", "theme-studio.css?v=9.9.9", "theme-studio.css?v=9.9.8")):
            with self.subTest(page=page, token=new):
                output = self.run_validate(dict(good, **{page: good[page].replace(old, new)}))
                self.assertIn("%s: %s cache token ?v=9.9.8, expected ?v=9.9.9" % (page, new.split("?")[0]), output)


class BetaPackageTests(unittest.TestCase):
    """build_static_site publishes a beta folder as it is, so it refuses any file its package does not vouch for."""

    def package(self, folder, extra=None):
        files = {"firmware.bin": b"app", "factory.json": b'{"version": "1"}', "BOARD-STATUS.txt": b"beta", "NOTICE": b"notice"}
        folder.mkdir(parents=True)
        with zipfile.ZipFile(folder / "bundle.zip", "w") as archive:
            for name, data in files.items():
                archive.writestr(name, data)
                (folder / name).write_bytes(data)
        records = {name: hashlib.sha256((folder / name).read_bytes()).hexdigest() for name in ("firmware.bin", "bundle.zip")}
        (folder / "SHA256SUMS.txt").write_text("".join("%s  %s\n" % (digest, name) for name, digest in records.items()), encoding="utf-8")
        for name, data in (extra or {}).items():
            (folder / name).parent.mkdir(parents=True, exist_ok=True)
            (folder / name).write_bytes(data)
        return records

    def test_files_listed_or_in_the_package_zip_pass(self):
        with tempfile.TemporaryDirectory() as temporary:
            folder = Path(temporary) / "guition_185_beta"
            site.check_beta_package(folder, self.package(folder))

    def test_unvouched_files_stop_the_build(self):
        for label, extra in (("extra file", {"notes.txt": b"x"}), ("edited manifest", {"factory.json": b'{"version": "2"}'}),
                             ("edited notice", {"NOTICE": b"other"}), ("nested file", {"old/factory.json": b'{"version": "1"}'})):
            with self.subTest(label), tempfile.TemporaryDirectory() as temporary:
                folder = Path(temporary) / "guition_185_beta"
                records = self.package(folder, extra)
                with self.assertRaisesRegex(ValueError, "Unverified beta package file: guition_185_beta/%s" % next(iter(extra))):
                    site.check_beta_package(folder, records)

    def test_carried_p4_manifests_pass_only_as_published(self):
        with tempfile.TemporaryDirectory() as temporary:
            folder = Path(temporary) / carry.BOARD
            fixtures = {name: (TOOLS.parent / "tests/fixtures" / ("waveshare-p4-knob-0.14.8-" + name)).read_bytes() for name in carry.MANIFESTS}
            records = self.package(folder, fixtures)
            site.check_beta_package(folder, records)
            (folder / "update-app1.json").write_bytes(fixtures["update-app1.json"].replace(b"6356992", b"6291456"))
            with self.assertRaisesRegex(ValueError, "waveshare_p4_knob/update-app1.json"):
                site.check_beta_package(folder, records)
            (folder / "update-app1.json").write_bytes(fixtures["update-app1.json"])
            other = Path(temporary) / "guition_185_beta"  # the pins are the P4 Knob's alone
            records = self.package(other, {"update.json": fixtures["update.json"]})
            with self.assertRaisesRegex(ValueError, "guition_185_beta/update.json"):
                site.check_beta_package(other, records)


class MergedImageTests(unittest.TestCase):
    def test_merged_images_stay_only_where_guides_and_tools_link_them(self):
        with tempfile.TemporaryDirectory() as temporary:
            source, output = Path(temporary) / "firmware", Path(temporary) / "site"
            boards = ("stopwatch", "lilygo_175", "m5dial", "chain_captain", "guition_185_beta", "waveshare", "waveshare_c5_169")
            for board in boards:
                (source / board).mkdir(parents=True)
                (source / board / "factory-0x0.bin").write_bytes(b"merged")
                (source / board / "firmware.bin").write_bytes(b"app")
            site.copy_site_files(source, output)
            kept = {board for board in boards if (output / board / "factory-0x0.bin").is_file()}
            self.assertEqual(kept, {"stopwatch", "lilygo_175", "m5dial", "chain_captain", "guition_185_beta"})
            self.assertTrue(all((output / board / "firmware.bin").is_file() for board in boards))

    def test_every_merged_image_a_guide_links_is_kept(self):
        linked = set()
        for page in [TOOLS.parent / "README.md", *(TOOLS.parent / "docs").rglob("*.md")]:
            linked |= set(re.findall(r"firmware/([a-z0-9_]+)/factory-0x0\.bin", page.read_text(encoding="utf-8")))
        self.assertTrue(linked)
        self.assertLessEqual(linked - {"waveshare"}, set(site.MERGED_IMAGE_BOARDS))


class DownloadsLinkTests(unittest.TestCase):
    def test_readme_downloads_link_opens_the_downloads_page(self):
        readme = (TOOLS.parent / "README.md").read_text(encoding="utf-8")
        self.assertIn("[Firmware downloads and checksums](https://github.com/valleytechsolutions/Dragon-Detector/releases)", readme)
        page = '<a href="https://github.com/valleytechsolutions/Dragon-Detector/releases">Firmware downloads and checksums</a> · ' \
               '<a href="https://github.com/valleytechsolutions/Dragon-Detector/releases">Release notes</a>'
        result = site.link_downloads_page(page, Path("guides/README.html"))
        self.assertIn('<a href="DOWNLOADS.html">Firmware downloads and checksums</a>', result)
        self.assertIn('<a href="https://github.com/valleytechsolutions/Dragon-Detector/releases">Release notes</a>', result)


class SiteEncodingTests(unittest.TestCase):
    def test_site_builder_names_utf8_for_every_text_read_and_write(self):
        # Windows' default code page would turn a manifest's UTF-8 em dash into mojibake on the downloads page.
        tree = ast.parse((TOOLS / "build_static_site.py").read_text(encoding="utf-8"))
        calls = [node for node in ast.walk(tree) if isinstance(node, ast.Call) and isinstance(node.func, ast.Attribute)
                 and node.func.attr in ("read_text", "write_text")]
        self.assertGreater(len(calls), 5)
        for call in calls:
            self.assertIn("encoding", [keyword.arg for keyword in call.keywords], "line %d" % call.lineno)


class PreviewTests(unittest.TestCase):
    """tools/preview_web_flasher.py: the local try-out of a built site before the owner uploads it."""

    def setUp(self):
        self.folder = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.folder)
        self.site = self.folder / "site"
        (self.site / "firmware" / "b").mkdir(parents=True)
        (self.site / "index.html").write_text("<!DOCTYPE html>front", encoding="utf-8")
        (self.site / "app.js").write_text("export{}", encoding="utf-8")
        (self.site / "firmware" / "b" / "firmware.bin").write_bytes(b"\xe9" * 64)
        (self.site / "firmware" / "b" / "update.json").write_text("{}", encoding="utf-8")

    def plan(self, files):
        path = self.folder / "plan.json"
        path.write_text(json.dumps({"version": "9.9.9", "files": files}), encoding="utf-8")
        return str(path)

    def test_plan_comparison_names_every_difference(self):
        files = deploy.site_files(str(self.site))
        self.assertEqual(preview.compare_with_plan(str(self.site), self.plan(files)), ("9.9.9", []))
        self.assertEqual(preview.compare_with_plan(str(self.site), str(self.folder / "absent.json")), (None, []))
        changed = dict(files, **{"app.js": [8, "0" * 64], "gone.js": [1, "0" * 64]})
        del changed["index.html"]
        _, differences = preview.compare_with_plan(str(self.site), self.plan(changed))
        self.assertEqual(differences, ["missing gone.js", "not in the plan index.html", "changed app.js"])

    def test_serves_the_site_read_only_with_fixed_types_and_no_caching(self):
        import threading
        import urllib.error
        import urllib.request
        server = preview.serve(str(self.site), 18765)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        base = "http://127.0.0.1:%d/" % server.server_address[1]
        expected = {"": "text/html", "companion": "text/html", "app.js?v=1": "text/javascript",
                    "firmware/b/update.json": "application/json", "firmware/b/firmware.bin": "application/octet-stream"}
        for path, kind in expected.items():
            with urllib.request.urlopen(base + path) as response:
                self.assertEqual(response.headers.get_content_type(), kind, path)
                self.assertEqual(response.headers["Cache-Control"], "no-store")
                self.assertEqual(response.headers["X-Content-Type-Options"], "nosniff")
        with urllib.request.urlopen(base + "companion") as response:
            self.assertEqual(response.read(), b"<!DOCTYPE html>front")
        (self.folder / "secret.txt").write_text("outside the site", encoding="utf-8")  # beside the site folder
        outside = [(path, "GET") for path in ("../secret.txt", "%2e%2e/secret.txt", "..%2fsecret.txt", "%2e%2e%2fsecret.txt",
                                               "firmware/../../secret.txt")]
        for path, method in outside + [("app.js", "PUT"), ("", "POST")]:
            with self.assertRaises(urllib.error.HTTPError, msg=path) as caught:
                urllib.request.urlopen(urllib.request.Request(base + path, data=b"x" if method != "GET" else None,
                                                              method=method))
            self.assertIn(caught.exception.code, (404, 405))
            caught.exception.close()
        self.assertEqual(server.server_address[0], "127.0.0.1")
        # A port already in use is never shared: the next preview moves on to the next port.
        second = preview.serve(str(self.site), server.server_address[1])
        self.addCleanup(second.server_close)
        self.assertNotEqual(second.server_address[1], server.server_address[1])


if __name__ == "__main__":
    unittest.main(verbosity=2)
