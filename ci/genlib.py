# Temporary: a library the size of a real one, made of invented pictures
import os, random, subprocess, sys
random.seed(1)
root = sys.argv[1]
N = 28500
PLACE = "2001:02:03 04:05:06"
bases = []
for i in range(60):
    big = i < 1
    w, h = (4000, 3000) if big else random.choice([(800, 600), (600, 800), (800, 450), (640, 640), (900, 400)])
    f = "/tmp/base%d.jpg" % i
    subprocess.run(["magick", "-size", "%dx%d" % (w, h), "plasma:fractal", "-quality", "85", f], check=True)
    lat, lon = random.uniform(36, 60), random.uniform(-9, 30)
    subprocess.run(["exiftool", "-q", "-overwrite_original", "-DateTimeOriginal=" + PLACE,
                    "-GPSLatitude=%f" % lat, "-GPSLatitudeRef=N", "-GPSLongitude=%f" % abs(lon),
                    "-GPSLongitudeRef=" + ("E" if lon >= 0 else "W"), f], check=True)
    data = open(f, "rb").read()
    assert PLACE.encode() in data
    bases.append((big, data))
for n in range(N):
    big, data = bases[0] if n % 100 == 0 else bases[1 + (n // 25) % 59]
    day = n // 25
    date = "%04d:%02d:%02d %02d:%02d:%02d" % (2016 + day // 336, 1 + day // 28 % 12, 1 + day % 28, 8 + n % 12, n % 60, n % 59)
    d = os.path.join(root, str(2016 + day // 336))
    os.makedirs(d, exist_ok=True)
    open(os.path.join(d, "p%05d.jpg" % n), "wb").write(data.replace(PLACE.encode(), date.encode()))
print("made", N)
