"""Makes the icon of the program from icon.png: src/platform/windows/racers2.ico and src/platform/sdl/Icon.cpp.

Needed only when icon.png changes; both files are in the repository. Needs Pillow: python tools/icon.py
"""
import io
import struct
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
SMALL = (16, 20, 24, 32, 40, 48, 64)    # as bitmaps, which every part of Windows can read
WINDOW = 64

picture = Image.open(ROOT / "icon.png").convert("RGBA")


def scaled(size):
    return picture.resize((size, size), Image.Resampling.BOX if picture.width % size == 0 else Image.Resampling.LANCZOS)


def bitmap(image):
    size = image.width
    mask_row = (size + 31) // 32 * 4
    header = struct.pack("<IiiHHIIiiII", 40, size, size * 2, 1, 32, 0, 0, 0, 0, 0, 0)
    pixels = image.transpose(Image.Transpose.FLIP_TOP_BOTTOM).tobytes("raw", "BGRA")
    return header + pixels + bytes(mask_row * size)


def png(image):
    data = io.BytesIO()
    image.save(data, "PNG", optimize=True)
    return data.getvalue()


entries = [(size, bitmap(scaled(size))) for size in SMALL] + [(256, png(scaled(256)))]
at = 6 + 16 * len(entries)
directory = struct.pack("<HHH", 0, 1, len(entries))
for size, data in entries:
    directory += struct.pack("<BBBBHHII", size % 256, size % 256, 0, 0, 1, 32, len(data), at)
    at += len(data)
(ROOT / "src/platform/windows/racers2.ico").write_bytes(directory + b"".join(data for _, data in entries))

pixels = struct.unpack(f">{WINDOW * WINDOW}I", scaled(WINDOW).tobytes())
lines = [", ".join(f"0x{p:08x}u" for p in pixels[i:i + 8]) for i in range(0, len(pixels), 8)]
text = f"""// Icon.cpp -- the icon of the window, made from icon.png by tools/icon.py. Port only.
#include "Icon.h"

const unsigned int WindowIcon[WINDOW_ICON_SIZE * WINDOW_ICON_SIZE] = {{
    {(',' + chr(10) + '    ').join(lines)}
}};
"""
(ROOT / "src/platform/sdl/Icon.cpp").write_text(text, encoding="ascii", newline="\n")
