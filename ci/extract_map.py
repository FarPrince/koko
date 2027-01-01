# Temporary: takes the low zooms of the newest Protomaps build as one small PMTiles file.
# Usage: extract_map.py output [limit in bytes]
import datetime, gzip, struct, sys, urllib.request
out, limit_bytes = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 95_000_000
def request(url, method="GET", span=None):
    r = urllib.request.Request(url, method=method, headers={"User-Agent": "map-extract/1"})
    if span: r.add_header("Range", "bytes=%d-%d" % (span[0], span[0] + span[1] - 1))
    return urllib.request.urlopen(r, timeout=300)
for back in range(10):
    day = (datetime.datetime.now(datetime.timezone.utc) - datetime.timedelta(days=back)).strftime("%Y%m%d")
    url = "https://build.protomaps.com/%s.pmtiles" % day
    try:
        request(url, "HEAD"); break
    except Exception as e:
        print(day, e)
else:
    sys.exit("no build found")
def fetch(offset, length):
    with request(url, span=(offset, length)) as r:
        assert r.status == 206, r.status
        data = r.read()
    assert len(data) == length
    return data
h = fetch(0, 127)
assert h[:7] == b"PMTiles" and h[7] == 3
root_offset, root_length = struct.unpack_from("<2Q", h, 8)
leaf_offset = struct.unpack_from("<Q", h, 40)[0]
data_offset = struct.unpack_from("<Q", h, 56)[0]
def unpack(data):
    if h[97] == 2: data = gzip.decompress(data)
    at = 0
    def varint():
        nonlocal at
        value = shift = 0
        while True:
            b = data[at]; at += 1
            value |= (b & 127) << shift; shift += 7
            if b < 128: return value
    n = varint(); entries = [[0, 0, 0, 0] for _ in range(n)]  # id, run, length, offset
    last = 0
    for e in entries: last += varint(); e[0] = last
    for e in entries: e[1] = varint()
    for e in entries: e[2] = varint()
    for i, e in enumerate(entries):
        v = varint(); e[3] = entries[i - 1][3] + entries[i - 1][2] if v == 0 and i else v - 1
    return entries
def up_to(z): return sum(4 ** i for i in range(z + 1))
def tiles(directory, limit):
    for e in directory:
        if e[0] >= limit: continue
        if e[1] == 0: yield from tiles(unpack(fetch(leaf_offset + e[3], e[2])), limit)
        else: yield [e[0], min(e[1], limit - e[0]), e[2], e[3]]
root = unpack(fetch(root_offset, root_length))
for zoom in (6,):  # no lower: if it does not fit, the app downloads it instead
    entries = sorted(tiles(root, up_to(zoom)))
    end = max(e[3] + e[2] for e in entries)
    print("zoom", zoom, "entries", len(entries), "bytes", end)
    if end < limit_bytes: break
else:
    sys.exit("too big")
def varint(n):
    b = bytearray()
    while n >= 128: b.append(n & 127 | 128); n >>= 7
    b.append(n); return bytes(b)
directory = bytearray(varint(len(entries))); last = 0
for e in entries: directory += varint(e[0] - last); last = e[0]
for i in (1, 2):
    for e in entries: directory += varint(e[i])
for e in entries: directory += varint(e[3] + 1)
header = bytearray(127); header[:8] = b"PMTiles\x03"
start = 127 + len(directory)
struct.pack_into("<8Q", header, 8, 127, len(directory), start, 0, start, 0, start, end)
header[96] = 1; header[97] = 1; header[98] = h[98]; header[99] = h[99]; header[101] = zoom
with open(out, "wb") as f:
    f.write(header); f.write(directory); f.write(fetch(data_offset, end))
print("build", day, "wrote", out, start + end, "bytes, zoom 0 to", zoom)
