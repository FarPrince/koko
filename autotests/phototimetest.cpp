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
};

QTEST_GUILESS_MAIN(PhotoTimeTest)

#include "phototimetest.moc"
