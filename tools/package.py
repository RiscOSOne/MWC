# Additions By Martin Eastwood
# SPDX-License-Identifier: MIT
"""Build and verify a RISC OS ZIP from the tracked HostFS-format files."""
from argparse import ArgumentParser
import hashlib
from pathlib import Path
import re
import struct
import subprocess
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

root = Path(__file__).resolve().parents[1]
parser = ArgumentParser(description=__doc__)
parser.add_argument("--titanium-module", type=Path, help="Package a native Titanium MWC module")
args = parser.parse_args()
archive = root / "downloads" / ("MWCTitanium.zip" if args.titanium_module else "A15Jobs.zip")
archive.parent.mkdir(exist_ok=True)
tracked = subprocess.check_output(["git", "ls-files", "-z", "A15Jobs"], cwd=root)
files = {}
for name in tracked.decode().strip("\0").split("\0"):
    if not name:
        continue
    path = root / name
    if path.is_symlink() or not path.is_file():
        raise ValueError(name)
    match = re.search(r",([0-9a-fA-F]{3})$", name)
    kind = int(match[1], 16) if match else 0xfff
    leaf = name[:match.start()] if match else name
    if leaf in files:
        raise ValueError(leaf)
    files[leaf] = (kind, path.read_bytes())
if "A15Jobs/!Cores/!RunImage" not in files:
    raise ValueError("Run from a checkout containing A15Jobs")
if args.titanium_module:
    files = {f"MWCTitanium/{name}": entry for name, entry in files.items()}
    files["MWCTitanium/MWC-Ti"] = (0xffa, args.titanium_module.read_bytes())
    files["MWCTitanium/ReadMe"] = (0xfff, (root / "native-titanium" / "ReadMe").read_bytes())
stamp = (1798243200 + 2208988800) * 100
with ZipFile(archive, "w") as z:
    for name, (kind, data) in sorted(files.items()):
        entry = ZipInfo(name, (2026, 12, 26, 0, 0, 0))
        entry.create_system = 13
        entry.compress_type = ZIP_DEFLATED
        entry.external_attr = 0x20
        load = 0xfff00000 | (kind << 8) | (stamp >> 32)
        entry.extra = struct.pack("<HH4sIIII", 0x4341, 20, b"ARC0", load,
                                  stamp & 0xffffffff, 0x33, 0)
        z.writestr(entry, data)
with ZipFile(archive) as z:
    assert z.testzip() is None and set(z.namelist()) == set(files)
    for entry in z.infolist():
        kind, data = files[entry.filename]
        tag, size, sig, load, _, attr, _ = struct.unpack("<HH4sIIII", entry.extra)
        assert (tag, size, sig, attr) == (0x4341, 20, b"ARC0", 0x33)
        assert ((load >> 8) & 0xfff) == kind and z.read(entry) == data
print(len(files), "files verified", hashlib.sha256(archive.read_bytes()).hexdigest())
