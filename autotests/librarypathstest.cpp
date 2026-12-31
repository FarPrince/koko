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
};

QTEST_GUILESS_MAIN(LibraryPathsTest)

#include "librarypathstest.moc"
