# Temporary: invented pictures, a person, and a tiny vector map in the PMTiles format
import gzip, os, sqlite3, struct, subprocess, sys
P = os.path.expanduser("~/Pictures"); D = os.path.expanduser("~/.local/share/koko")
def run(*a): subprocess.run(a, check=True)
def varint(n):
    out = bytearray()
    while True:
        b = n & 127; n >>= 7
        out.append(b | (128 if n else 0))
        if not n: return bytes(out)
def field(num, data): return varint(num << 3 | 2) + varint(len(data)) + data
def num(n, v): return varint(n << 3) + varint(v)
def zz(v): return (v << 1) ^ (v >> 31)
def geometry(points, close):
    out = [1 << 3 | 1]; x = y = 0
    for i, (px, py) in enumerate(points):
        if i == 1: out.append((len(points) - 1) << 3 | 2)
        out += [zz(px - x), zz(py - y)]; x, y = px, py
    if close: out.append(1 << 3 | 7)
    return b"".join(varint(v) for v in out)
def layer(name, features):
    keys, values, out = [], [], b""
    for kind, type_, points, props in features:
        tags = []
        for k, v in props.items():
            if k not in keys: keys.append(k)
            values.append(v); tags += [keys.index(k), len(values) - 1]
        out += field(2, field(2, b"".join(varint(t) for t in tags)) + num(3, type_) + field(4, geometry(points, type_ == 3)))
    body = field(1, name.encode()) + out + b"".join(field(3, k.encode()) for k in keys) + b"".join(field(4, field(1, v.encode())) for v in values) + num(5, 4096) + num(15, 2)
    return field(3, body)
tile = (layer("earth", [("earth", 3, [(300, 300), (3800, 500), (3500, 3700), (500, 3500)], {"kind": "earth"})])
        + layer("water", [("lake", 3, [(1500, 1500), (2300, 1600), (2100, 2300)], {"kind": "lake"})])
        + layer("boundaries", [("country", 2, [(400, 2000), (2000, 2600), (3700, 2200)], {"kind": "country"})])
        + layer("roads", [("highway", 2, [(600, 600), (3400, 3200)], {"kind": "highway"})])
        + layer("places", [("c", 1, [(2000, 900)], {"kind": "country", "name": "Testland"}), ("l", 1, [(1100, 3000)], {"kind": "locality", "name": "Sampleton"})]))
data = gzip.compress(tile)
# One tile stands for every tile of zoom 0 to 7, listed in a further directory as in real archives
def directory(entries):
    out = varint(len(entries)); last = 0
    for e in entries: out += varint(e[0] - last); last = e[0]
    for e in entries: out += varint(e[1])
    for e in entries: out += varint(e[2])
    for e in entries: out += varint(e[3] + 1)
    return gzip.compress(out)
count = sum(4 ** z for z in range(8))
leaf = directory([(0, count, len(data), 0)])
root = directory([(0, 0, len(leaf), 0)])
header = bytearray(127); header[0:7] = b"PMTiles"; header[7] = 3
struct.pack_into("<8Q", header, 8, 127, len(root), 127 + len(root), 0, 127 + len(root), len(leaf), 127 + len(root) + len(leaf), len(data))
header[96] = 1; header[97] = 2; header[98] = 2; header[99] = 1; header[101] = 7
os.makedirs(D, exist_ok=True)
if sys.argv[1] == "map":
    import datetime
    day = (datetime.datetime.now(datetime.timezone.utc) - datetime.timedelta(days=2)).strftime("%Y%m%d")
    os.makedirs("/tmp/www", exist_ok=True)
    open("/tmp/www/%s.pmtiles" % day, "wb").write(bytes(header) + root + leaf + data)
    sys.exit()
os.makedirs(P + "/Trips", exist_ok=True)
for i in range(24):
    w, h = [(600, 800), (800, 600), (450, 800), (700, 700)][i % 4]
    f = P + "/Trips/n%02d.jpg" % i
    run("magick", "-size", "%dx%d" % (w, h), "gradient:hsl(%d,60%%,55%%)-hsl(%d,60%%,25%%)" % (i * 15, i * 15 + 40), f)
    run("exiftool", "-q", "-overwrite_original", "-DateTimeOriginal=2026:12:%02d 12:00:%02d" % (28 - i // 8, i), "-GPSLatitude=%f" % (40.2 + i % 6 * 0.04), "-GPSLatitudeRef=N", "-GPSLongitude=%f" % (74.6 + i // 6 * 0.05), "-GPSLongitudeRef=W", f)
# Portrait video, as phones make them
run("ffmpeg", "-v", "error", "-f", "lavfi", "-i", "testsrc=size=360x640:rate=10:duration=3", "-pix_fmt", "yuv420p", P + "/Trips/clip.mp4")
os.utime(P + "/Trips/clip.mp4", (1798459200, 1798459200))
