# Temporary: turns the public domain Natural Earth II raster (equirectangular) into a Web Mercator square
import math, sys
from PIL import Image
Image.MAX_IMAGE_PIXELS = None
src = Image.open(sys.argv[1]).convert("RGB")
size = 4096
wide = src.resize((size, src.height), Image.LANCZOS)
out = Image.new("RGB", (size, size))
for y in range(size):
    lat = math.degrees(math.atan(math.sinh(math.pi * (1 - 2 * (y + 0.5) / size))))
    pos = (90 - lat) / 180 * wide.height - 0.5
    a = max(0, min(wide.height - 1, int(math.floor(pos))))
    b = min(wide.height - 1, a + 1)
    out.paste(Image.blend(wide.crop((0, a, size, a + 1)), wide.crop((0, b, size, b + 1)), max(0.0, min(1.0, pos - a))), (0, y))
out.save(sys.argv[2], quality=72, optimize=True, progressive=True)
