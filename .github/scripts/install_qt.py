"""Install the Qt 6.11.2 SDK components needed to build and package ThermoSuite."""
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import urllib.request
import xml.etree.ElementTree as ET

ROOT = "https://download.qt.io/online/qtsdkrepository"
PLATFORMS = {
    "win32": ("windows_x86", "qt6_6112_msvc2022_64", "win64_msvc2022_64"),
    "linux": ("linux_x64", "qt6_6112", "linux_gcc_64"),
    "darwin": ("mac_x64", "qt6_6112", "clang_64"),
}


def retrieve(url, target):
    with urllib.request.urlopen(url, timeout=90) as response, target.open("wb") as output:
        shutil.copyfileobj(response, output)


def main():
    host, repo, kit = PLATFORMS[sys.platform]
    base = f"{ROOT}/{host}/desktop/qt6_6112/{repo}"
    package = f"qt.qt6.6112.{kit}"
    target = Path(sys.argv[1]).resolve()
    target.mkdir(parents=True, exist_ok=False)
    extractor = shutil.which("7z") or shutil.which("7zz")
    if not extractor:
        raise RuntimeError("7-Zip is required to extract official Qt archives")

    with tempfile.TemporaryDirectory() as temporary:
        cache = Path(temporary)
        index = cache / "Updates.xml"
        retrieve(f"{base}/Updates.xml", index)
        metadata = next(p for p in ET.parse(index).findall("PackageUpdate")
                        if p.findtext("Name") == package)
        archives = metadata.findtext("DownloadableArchives").split(",")
        features = ("qtbase-", "icu-", "qttranslations-")
        if sys.platform == "win32":
            features += ("qttools-",)  # windeployqt uses lconvert for Qt translations.
        for name in (name.strip() for name in archives):
            if not name.startswith(features):
                continue
            versioned = metadata.findtext("Version") + name
            url = f"{base}/{package}/{versioned}"
            archive = cache / versioned
            checksum = cache / (versioned + ".sha1")
            retrieve(url, archive)
            retrieve(url + ".sha1", checksum)
            expected = re.search(r"[a-fA-F0-9]{40}", checksum.read_text()).group()
            with archive.open("rb") as contents:
                if hashlib.file_digest(contents, "sha1").hexdigest() != expected.lower():
                    raise RuntimeError(f"Qt archive checksum mismatch: {name}")
            subprocess.run([extractor, "x", "-y", f"-o{target}", str(archive)], check=True)

    matches = list(target.rglob("Qt6Config.cmake"))
    if len(matches) != 1:
        raise RuntimeError("Expected exactly one Qt CMake configuration")
    prefix = matches[0].parents[3]
    if sys.platform == "linux":
        # The standalone ICU archive has no Qt SDK path prefix.
        for library in target.glob("libicu*.so*"):
            library.rename(prefix / "lib" / library.name)
    configuration = prefix / "bin" / "qt.conf"
    if not configuration.exists():
        configuration.write_text("[Paths]\nPrefix=..\n", encoding="ascii")
    with open(os.environ["GITHUB_ENV"], "a", encoding="utf-8") as environment:
        print(f"THERMOSUITE_QT={prefix}", file=environment)
        if sys.platform == "linux":
            lib = prefix / "lib"
            print(f"LD_LIBRARY_PATH={lib}", file=environment)
            print(f"LDFLAGS=-Wl,-rpath-link,{lib}", file=environment)
    with open(os.environ["GITHUB_PATH"], "a", encoding="utf-8") as paths:
        print(prefix / "bin", file=paths)


if __name__ == "__main__":
    main()
