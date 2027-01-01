# Temporary: adds timing lines to the sources before a measuring build
import re
def edit(path, old, new, count=1):
    s = open(path).read()
    assert old in s, (path, old)
    open(path, "w").write(s.replace(old, new, count))
open("src/perflog.h", "w").write('''#pragma once
#include <QDateTime>
#include <QElapsedTimer>
#include <cstdio>
struct PerfScope {
    const char *name;
    QElapsedTimer timer;
    explicit PerfScope(const char *n) : name(n) { timer.start(); }
    ~PerfScope() { fprintf(stderr, "PERF %s %lld at %lld\\n", name, (long long)timer.elapsed(), (long long)QDateTime::currentMSecsSinceEpoch()); }
};
''')
def scope(path, signature, name, include='"perflog.h"'):
    s = open(path).read()
    i = s.index(signature)
    j = s.index("{\n", i) + 2
    s = s[:j] + '    PerfScope perf("%s");\n' % name + s[j:]
    s = s.replace("#include", '#include %s\n#include' % include, 1)
    open(path, "w").write(s)
scope("src/models/galleryallimagesmodel.cpp", "void GalleryAllImagesModel::populate()", "populate", '"../perflog.h"')
scope("src/models/picturegrouper.cpp", "void PictureGrouper::rebuild()", "group", '"../perflog.h"')
scope("src/models/galleryplacesmodel.cpp", "void GeoPhotoIndex::refresh()", "geo-refresh", '"../perflog.h"')
s = open("src/models/galleryplacesmodel.cpp").read()
s = s.replace("void GalleryPlacesModel::rebuild()\n{\n", 'void GalleryPlacesModel::rebuild()\n{\n    PerfScope perf("places");\n')
open("src/models/galleryplacesmodel.cpp", "w").write(s)
# The whole-window stall watch: any gap in a 20 ms timer is time the interface was frozen
edit("src/main.cpp", "    QQmlApplicationEngine engine;\n", '''    static qint64 perfLast = QDateTime::currentMSecsSinceEpoch();
    fprintf(stderr, "PERF start 0 at %lld\\n", (long long)perfLast);
    auto perfBeat = new QTimer(&app);
    QObject::connect(perfBeat, &QTimer::timeout, &app, [] {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (now - perfLast > 100) {
            fprintf(stderr, "PERF stall %lld at %lld\\n", (long long)(now - perfLast), (long long)now);
        }
        perfLast = now;
    });
    perfBeat->start(20);
    QQmlApplicationEngine engine;
''')
edit("src/qml/gallery/PictureGrid.qml", "        root.bands = buildBands();\n", '''        const perfStart = Date.now();
        root.bands = buildBands();
        console.log("PERF bands", Date.now() - perfStart, "at", Date.now());
''')
