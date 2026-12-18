"""Resolve generated firmware downloads against the release directory under test."""
from pathlib import Path
from urllib.parse import unquote, urlsplit


def resolve_document_link(root: Path, document: Path, target: str, firmware: Path) -> Path:
    source = (document.parent / unquote(urlsplit(target).path)).resolve()
    try:
        relative = source.relative_to((root / "firmware").resolve())
    except ValueError:
        return source
    # Public release links are firmware/<board>/<artifact>. Source headers and
    # implementation links must continue to resolve in the owning source tree.
    if (len(relative.parts) == 2 and relative.parts[0] not in {"src", "include"}
            and source.suffix.lower() in {".zip", ".bin", ".json", ".txt"}):
        return firmware.resolve() / relative
    return source
