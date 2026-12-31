// SPDX-FileCopyrightText: 2026 FarPrince
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "../src/phototime.h"

#include <QTest>

class PhotoTimeTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void offsets()
    {
        QCOMPARE(PhotoTime::parseUtcOffset(QStringLiteral("+05:30")), std::optional<int>(19800));
        QCOMPARE(PhotoTime::parseUtcOffset(QStringLiteral("-08:00")), std::optional<int>(-28800));
        QCOMPARE(PhotoTime::parseUtcOffset(QStringLiteral("+00:00")), std::optional<int>(0));
        QVERIFY(!PhotoTime::parseUtcOffset(QString()));
        QVERIFY(!PhotoTime::parseUtcOffset(QStringLiteral("   :  ")));
        QVERIFY(!PhotoTime::parseUtcOffset(QStringLiteral("+99:00")));
        QCOMPARE(PhotoTime::utcOffsetName(-12600), QStringLiteral("UTC-03:30"));
    }

    void formatting()
    {
        QLocale::setDefault(QLocale::c());
        const QDateTime time(QDate(2026, 12, 28), QTime(16, 32), QTimeZone::UTC);
        const QString plain = PhotoTime::format(time, std::nullopt);
        QVERIFY(plain.contains(QStringLiteral("16:32")));
        QVERIFY(!plain.contains(QStringLiteral("UTC")));
        QCOMPARE(PhotoTime::format(time, 19800), plain + QStringLiteral(" UTC+05:30"));
        QCOMPARE(PhotoTime::format(time, 7200, QStringLiteral("EET")), plain + QStringLiteral(" EET"));
    }

    void datesFromFiles()
    {
        const QDateTime modified(QDate(2022, 5, 14), QTime(21, 5, 9), QTimeZone::UTC);
        const auto when = [&modified](const QString &name) {
            return PhotoTime::fromFile(name, modified);
        };
        QCOMPARE(when(QStringLiteral("20180312_101500.mp4")).clock, QDateTime(QDate(2018, 3, 12), QTime(10, 15, 0), QTimeZone::UTC));
        QVERIFY(!when(QStringLiteral("20180312_101500.mp4")).utcOffset);
        QCOMPARE(when(QStringLiteral("IMG-20180401-WA0001.jpg")).clock.date(), QDate(2018, 4, 1));
        QVERIFY(!when(QStringLiteral("IMG-20180401-WA0001.jpg")).hasTime);
        QCOMPARE(when(QStringLiteral("WhatsApp Image 2018-06-09 at 14.30.45.jpeg")).clock.time(), QTime(14, 30, 45));
        // No date in the name: the modification time
        for (const char *name : {"123456789__ABCDEF01-2345-6789-ABCD-EF0123456789.jpg", "IMG_0001.MOV", "20991231_000000.jpg", "20181341.jpg"}) {
            QCOMPARE(when(QString::fromLatin1(name)).clock, modified);
            QVERIFY(when(QString::fromLatin1(name)).utcOffset);
        }
        // A name with only a date takes its time from the file when both agree on the day
        QCOMPARE(when(QStringLiteral("IMG-20220514-WA0001.jpg")).clock, modified);
    }
};

QTEST_GUILESS_MAIN(PhotoTimeTest)

#include "phototimetest.moc"
