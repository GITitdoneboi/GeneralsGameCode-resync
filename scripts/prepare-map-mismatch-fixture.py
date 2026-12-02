from pathlib import Path
import struct
import sys

archive = Path(sys.argv[1]).read_bytes()
target = Path(sys.argv[2])
if archive[:4] not in (b"BIGF", b"BIG4"):
    raise ValueError("Invalid BIG archive")
count = struct.unpack_from(">I", archive, 8)[0]
offset = 16
for _ in range(count):
    start, size = struct.unpack_from(">II", archive, offset)
    end = archive.index(b"\0", offset + 8)
    name = archive[offset + 8:end].decode("ascii").lower().replace("/", "\\")
    offset = end + 1
    if name == r"maps\twilight flame\twilight flame.map":
        if not 0 < size <= len(archive)-start:
            raise ValueError("Invalid map bounds")
        target.parent.mkdir(parents=True, exist_ok=True)
        if target.exists():
            raise ValueError("Refusing to overwrite a map")
        target.write_bytes(archive[start:start+size] + b"\x00")
        print(f"Test-only selected-map byte difference: {size} -> {size+1}")
        break
else:
    raise ValueError("Selected map not found")
