"""Convert Lua source files to a C header for a self-contained executable."""
import sys
from pathlib import Path

output, *sources = map(Path, sys.argv[1:])
with output.open("w", encoding="ascii") as header:
    for source in sources:
        name = f"script_{source.stem}"
        header.write(f"static const unsigned char {name}[] = {{\n")
        data = source.read_bytes()
        for start in range(0, len(data), 16):
            row = ", ".join(str(byte) for byte in data[start:start + 16])
            header.write(f"    {row},\n")
        header.write("};\n")
