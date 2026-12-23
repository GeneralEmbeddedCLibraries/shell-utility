#!/usr/bin/env python3
"""Write latest.json for a release: version, date, notes and one file per system.

    python scripts/make_manifest.py <folder with the release files>

The version comes from CMakeLists.txt, the notes from its section in
CHANGE_LOG.md. The tool reads latest.json from the newest GitHub release
(APP_UPDATE_URL in CMakeLists.txt) and takes the files next to it.
"""
import datetime
import hashlib
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
FILES = {
    "windows": "Shell_Utility-v{0}-win64.zip",
    "linux": "Shell_Utility-v{0}-x86_64.AppImage",
}


def main():
    folder = pathlib.Path(sys.argv[1])

    cmake = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    version = re.search(r"project\(Shell_Utility VERSION ([0-9.]+)", cmake).group(1)

    log = (ROOT / "CHANGE_LOG.md").read_text(encoding="utf-8")
    section = re.search(r"^## V" + re.escape(version) + r"[^\n]*\n(.*?)(?=^## V|^---|\Z)", log, re.S | re.M)
    if not section:
        sys.exit(f"CHANGE_LOG.md has no section for V{version}")

    files = {}
    for system, pattern in FILES.items():
        path = folder / pattern.format(version)
        if not path.is_file():
            sys.exit(f"Missing: {path}")
        data = path.read_bytes()
        files[system] = {"url": path.name, "size": len(data), "sha256": hashlib.sha256(data).hexdigest()}

    manifest = {
        "version": version,
        "date": datetime.date.today().isoformat(),
        "notes": section.group(1).strip(),
        "files": files,
    }
    (folder / "latest.json").write_bytes((json.dumps(manifest, indent=2) + "\n").encode("utf-8"))
    print(f"latest.json for V{version}: " + ", ".join(f["url"] for f in files.values()))


if __name__ == "__main__":
    main()
