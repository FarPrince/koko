/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include <QTest>

#include "../src/librarypaths.h"

using namespace Qt::StringLiterals;

class LibraryPathsTest : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void addAndRemove()
    {
        const QStringList pictures{u"/home/u/Pictures"_s};
        QStringList added;
        QStringList removed;
        const auto shown = [&](const QString &path) {
            return LibraryPaths::contains(path, pictures + added, removed);
        };

        QVERIFY(shown(u"/home/u/Pictures/a.jpg"_s));
        QVERIFY(!shown(u"/home/u/Pictures2/a.jpg"_s));

        LibraryPaths::add(u"/mnt/photos/"_s, pictures, added, removed);
        QVERIFY(shown(u"/mnt/photos/2026/a.jpg"_s));

        LibraryPaths::remove(u"/home/u/Pictures/Screenshots"_s, pictures, added, removed);
        QVERIFY(!shown(u"/home/u/Pictures/Screenshots/a.png"_s));
        QVERIFY(shown(u"/home/u/Pictures/a.jpg"_s));

        LibraryPaths::add(u"/home/u/Pictures/Screenshots"_s, pictures, added, removed);
        QVERIFY(shown(u"/home/u/Pictures/Screenshots/a.png"_s));
        QCOMPARE(removed, QStringList());
        QCOMPARE(added, QStringList{u"/mnt/photos"_s});

        LibraryPaths::remove(u"/mnt/photos"_s, pictures, added, removed);
        QVERIFY(!shown(u"/mnt/photos/2026/a.jpg"_s));
        QCOMPARE(added, QStringList());
        QCOMPARE(removed, QStringList());

        LibraryPaths::remove(u"/home/u/Pictures"_s, pictures, added, removed);
        QVERIFY(!shown(u"/home/u/Pictures/a.jpg"_s));
    }

    void hiddenFolders()
    {
        const QStringList roots{u"/home/u/Pictures"_s};
        const auto shown = [&roots](const QString &path) {
            return LibraryPaths::contains(path, roots, {});
        };

        QVERIFY(shown(u"/home/u/Pictures/Trip/.raw (RAW)/a.nef"_s));
        QVERIFY(!shown(u"/home/u/Pictures/.thumbnails/a.jpg"_s));
        QVERIFY(!shown(u"/home/u/Pictures/x/.Trash-1000/files/a.jpg"_s));
        QVERIFY(!shown(u"/home/u/Pictures/.stversions/a.jpg"_s));
        // Added by hand, it is shown
        QStringList added;
        QStringList removed;
        LibraryPaths::add(u"/home/u/Pictures/.thumbnails"_s, roots, added, removed);
        QVERIFY(LibraryPaths::contains(u"/home/u/Pictures/.thumbnails/a.jpg"_s, roots + added, removed));
    }

    void treeStartsAtListedFolders()
    {
        const QStringList roots{u"/home/u/Pictures"_s, u"/media/disk/a/Holiday"_s, u"/home/u/Pictures/Scans"_s};
        const auto top = [&roots](const QString &path, const QStringList &removed = {}) {
            return LibraryPaths::topFolder(path, roots, removed);
        };

        QCOMPARE(top(u"/media/disk/a/Holiday/2026/x.jpg"_s), u"/media/disk/a/Holiday"_s);
        QCOMPARE(top(u"/home/u/Pictures/Scans/x.jpg"_s), u"/home/u/Pictures"_s);
        // Removing a folder in between leaves the re-added one on its own
        QCOMPARE(top(u"/home/u/Pictures/Scans/x.jpg"_s, {u"/home/u/Pictures"_s}), u"/home/u/Pictures/Scans"_s);
        QCOMPARE(top(u"/media/disk/a/x.jpg"_s), QString());
    }
};

QTEST_GUILESS_MAIN(LibraryPathsTest)

#include "librarypathstest.moc"
