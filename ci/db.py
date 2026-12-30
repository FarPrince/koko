import os, sqlite3
db = os.path.expanduser("~/.local/share/koko/faces.sqlite3")
if not os.path.exists(db):
    print("no face database")
else:
    c = sqlite3.connect(db)
    print("scanned", c.execute("select count(*) from scanned").fetchone()[0])
    for row in c.execute("select personId, imageUrl from faces order by personId"):
        print("face: person", row[0], os.path.basename(row[1]))
