import json, sys, time, urllib.parse, urllib.request
out = sys.argv[1]
UA = {"User-Agent": "koko-ci-smoke/1.0"}
def get(url):
    return urllib.request.urlopen(urllib.request.Request(url, headers=UA), timeout=60).read()
for person, query in [("armstrong", "Neil Armstrong official portrait NASA"), ("ride", "Sally Ride portrait NASA"), ("jemison", "Mae Jemison portrait NASA")]:
    q = urllib.parse.urlencode({"action": "query", "format": "json", "generator": "search", "gsrnamespace": 6, "gsrlimit": 12,
                                "gsrsearch": query + " filetype:bitmap", "prop": "imageinfo", "iiprop": "url|extmetadata", "iiurlwidth": 900})
    pages = json.loads(get("https://commons.wikimedia.org/w/api.php?" + q)).get("query", {}).get("pages", {})
    n = 0
    for page in sorted(pages.values(), key=lambda p: p["index"]):
        info = page["imageinfo"][0]
        licence = info["extmetadata"].get("LicenseShortName", {}).get("value", "")
        if not (licence.startswith("Public domain") or licence.startswith("CC0")):
            continue
        try:
            open(f"{out}/{person}{n}.jpg", "wb").write(get(info.get("thumburl") or info["url"]))
        except Exception as e:
            print("skip", e); time.sleep(5); continue
        print(person, n, page["title"], licence)
        n += 1
        time.sleep(2)
        if n == 3:
            break
