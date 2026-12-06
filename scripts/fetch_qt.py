"""Download one Qt package from the official Qt online repository and unpack it.

Used because Qt 6.12's repository layout is newer than what aqtinstall understands.
Needs: pip install py7zr

Example:
  python fetch_qt.py https://download.qt.io/online/qtsdkrepository/mac_x64/ios/qt6_6121/qt6_6121_device \
      qt.qt6.6121.qtforios.device ~/Qt/6.12.1/ios
"""
import os
import sys
import tempfile
import urllib.request
import xml.etree.ElementTree as ET

import py7zr


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    base, package, outdir = sys.argv[1].rstrip("/"), sys.argv[2], os.path.expanduser(sys.argv[3])
    os.makedirs(outdir, exist_ok=True)

    with urllib.request.urlopen(base + "/Updates.xml") as response:
        root = ET.fromstring(response.read())

    for update in root.findall("PackageUpdate"):
        if update.findtext("Name") != package:
            continue
        version = update.findtext("Version")
        archives = [a.strip() for a in (update.findtext("DownloadableArchives") or "").split(",") if a.strip()]
        with tempfile.TemporaryDirectory() as tmp:
            for archive in archives:
                path = os.path.join(tmp, archive)
                urllib.request.urlretrieve(f"{base}/{package}/{version}{archive}", path)
                # The ICU archive (Linux) holds bare .so files; Qt's tools look for them in lib/.
                target = os.path.join(outdir, "lib") if archive.startswith("icu-") else outdir
                with py7zr.SevenZipFile(path) as z:
                    z.extractall(target)
                print("unpacked", archive, flush=True)
        return
    sys.exit(f"package {package} not found in {base}/Updates.xml")


if __name__ == "__main__":
    main()
