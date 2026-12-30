import json, subprocess, sys, time, urllib.parse, urllib.request
out = sys.argv[1]
UA = {"User-Agent": "ci-smoke-test/1.0"}
def get(url):
    return urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=60).read()
def commons(title):
    return "https://commons.wikimedia.org/wiki/Special:FilePath/" + urllib.parse.quote(title) + "?width=900"
def nasa(query):
    items = json.loads(get("https://images-api.nasa.gov/search?" + urllib.parse.urlencode({"q": query, "media_type": "image"})))["collection"]["items"]
    for item in items[:3]:
        nid = item["data"][0]["nasa_id"]
        yield f"https://images-assets.nasa.gov/image/{urllib.parse.quote(nid)}/{urllib.parse.quote(nid)}~medium.jpg"
# Public domain NASA portraits
people = {
    "armstrong": [lambda: [commons("Neil Armstrong pose.jpg")], lambda: nasa("Neil Armstrong portrait")],
    "ride": [lambda: [commons("Sally Ride (1984).jpg")], lambda: nasa("Sally Ride portrait")],
    "collins": [lambda: ["https://raw.githubusercontent.com/scikit-image/scikit-image/v0.22.0/skimage/data/astronaut.png"]],
}
for person, sources in people.items():
    for source in sources:
        try:
            url = list(source())[0]
            data = get(url)
        except Exception as e:
            print("face: failed", person, e); time.sleep(5); continue
        base = f"{out}/{person}"
        open(base + "0.jpg", "wb").write(data)
        # Variants of the same portrait, so there is something to group
        subprocess.run(["magick", base + "0.jpg", "-flop", base + "1.jpg"], check=True)
        subprocess.run(["magick", base + "0.jpg", "-modulate", "115,85", "-rotate", "4", base + "2.jpg"], check=True)
        print("face: got", person, url, len(data))
        break
