# Publishing

The current source is built from the repository root. See [BUILDING.md](BUILDING.md) and [FLASHING.md](FLASHING.md).

The firmware workflow runs native and browser checks, then builds and packages
every stable board profile. Each artifact contains split images, a merged factory
image, factory/update ESP Web Tools manifests, build metadata and checksums.
These are CI artifacts; pushing source does not publish a new firmware release.

Enable **GitHub Actions** as the Pages source in repository Settings → Pages.
The Pages workflow publishes `hosting/github-pages/index.html` as both the entry
page and the custom 404 page. It forwards the
[old GitHub Pages address](https://valleytechsolutions.github.io/Dragon-Detector/)
to the primary flasher, preserving tabs, query parameters and guide paths.
It runs on changes to that page, its tests or the workflow on `main`, and can also
be dispatched manually. Firmware builds do not overwrite this forwarding page.

## Independent hosting

The primary flasher is [valleytech-dragon-detector.pages.dev](https://valleytech-dragon-detector.pages.dev/).
GitHub access was verified restored on October 30, 2026. Keep the repository
website field and README install links pointed at this primary URL. See
[hosting status](HOSTING-STATUS.md). A Gitea copy does not deploy either host.

To preview the site with its standalone guides and verified firmware downloads,
build it into a new, empty output directory and check it:

```sh
python -m pip install -r tools/requirements-site.txt
python tools/build_static_site.py --output .build/site
python tools/validate_release.py --firmware-dir .build/site/firmware
node tools/check_web_manifests.mjs --firmware-dir .build/site/firmware
node --test tests/*.test.js
python -m http.server 8765 --bind 127.0.0.1 --directory .build/site
```

The packager verifies each firmware package and every image in it against its
checksums, keeps factory/update manifests and their split images, generates
local HTML guides and a download index, and rejects files larger than the static
host's 25 MiB limit. Merged factory images are kept only for the M5Stack
StopWatch C152, LILYGO AMOLED 1.75, M5Stack Dial, M5Stack Chain Captain and the
Guition beta; the web installer uses split images on every board. Source
archives and the other merged images stay in each board's ZIP.

Do not upload `.work/`, `.pio/`, device flash backups, scan contacts, raw packet captures, credentials or local serial logs. Generated current firmware lives in CI artifacts / Pages, not under a misleading older version filename. Earlier board releases remain under `hardware/` with original licenses.
