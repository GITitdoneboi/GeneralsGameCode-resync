"""Extract only into the isolated test runtime; never change installed data."""
import re
import struct
import sys
from pathlib import Path

source, destination, height = sys.argv[1:]
archive = Path(source).read_bytes()
if archive[:4] not in (b"BIGF", b"BIG4"):
    raise ValueError("Invalid BIG archive")
count = struct.unpack_from(">I", archive, 8)[0]
offset = 16
for _ in range(count):
    start, size = struct.unpack_from(">II", archive, offset)
    end = archive.index(b"\0", offset + 8)
    name = archive[offset + 8:end].decode("ascii").lower().replace("/", "\\")
    offset = end + 1
    if name == r"data\ini\gamedata.ini":
        data, replacements = re.subn(
            rb"(?im)^([ \t]*MaxCameraHeight[ \t]*=[ \t]*)[0-9.]+",
            lambda match: match.group(1) + (height + ".0").encode("ascii"),
            archive[start:start + size],
        )
        if replacements != 1:
            raise ValueError("Expected exactly one camera height")
        output = Path(destination)
        output.parent.mkdir(parents=True, exist_ok=True)
        output.write_bytes(data)
        print("Test-only MaxCameraHeight:", height)
        break
else:
    raise ValueError("GameData.ini not found")
