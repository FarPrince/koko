// SPDX-FileCopyrightText: 2026 FarPrince
// SPDX-License-Identifier: LGPL-2.0-or-later

#pragma once

#include <QDateTime>
#include <QLocale>
#include <QRegularExpression>
#include <QString>
#include <QTimeZone>

#include <optional>

namespace PhotoTime
{
// Exif OffsetTime tags, such as "+05:30", as seconds ahead of UTC
inline std::optional<int> parseUtcOffset(const QString &text)
{
    const QString s = text.trimmed();
    if (s.size() != 6 || (s[0] != u'+' && s[0] != u'-') || s[3] != u':') {
        return std::nullopt;
    }
    bool hoursOk = false;
    bool minutesOk = false;
    const int hours = QStringView(s).mid(1, 2).toInt(&hoursOk);
    const int minutes = QStringView(s).mid(4, 2).toInt(&minutesOk);
    if (!hoursOk || !minutesOk || hours > 14 || minutes < 0 || minutes > 59) {
        return std::nullopt;
    }
    const int seconds = hours * 3600 + minutes * 60;
    return s[0] == u'-' ? -seconds : seconds;
}

inline QString utcOffsetName(int seconds)
{
    const int minutes = qAbs(seconds) / 60;
    return QStringLiteral("UTC%1%2:%3")
        .arg(seconds < 0 ? u'-' : u'+')
        .arg(minutes / 60, 2, 10, QLatin1Char('0'))
        .arg(minutes % 60, 2, 10, QLatin1Char('0'));
}

// The date and clock time as they are, followed by the time zone only when it is known
inline QString format(const QDateTime &dateTime, std::optional<int> utcOffset, const QString &zoneName = {}, bool hasTime = true)
{
    const QLocale locale;
    QString text = locale.toString(dateTime.date(), QLocale::LongFormat);
    if (!hasTime) {
        return text;
    }
    text += QLatin1Char(' ') + locale.toString(dateTime.time(), QLocale::ShortFormat);
    if (utcOffset) {
        text += QLatin1Char(' ') + (zoneName.isEmpty() ? utcOffsetName(*utcOffset) : zoneName);
    }
    return text;
}

// When a picture was taken, as the clock time there, labelled UTC so that it is never converted
struct Taken {
    QDateTime clock;
    std::optional<int> utcOffset;
    QString zoneName;
    bool hasTime = true;
};

// For a file without a date inside it: the date in its name, such as IMG-20180401-WA0001 or
// 20180312_101500, and otherwise the time the file was last modified (local time). The time the
// file was created is no use, as copying a library sets it to the day of the copy.
inline Taken fromFile(const QString &fileName, const QDateTime &modified)
{
    static const QRegularExpression pattern(QStringLiteral(
        "(?<!\\d)((?:19|20)\\d\\d)([-_]?)(0[1-9]|1[0-2])\\2(0[1-9]|[12]\\d|3[01])"
        "(?:(?:[-_ T]| at )([01]\\d|2[0-3])[-_.]?([0-5]\\d)[-_.]?([0-5]\\d))?(?!\\d)"));

    Taken taken;
    const auto match = pattern.match(fileName);
    const QDate named = match.hasMatch() ? QDate(match.captured(1).toInt(), match.captured(3).toInt(), match.captured(4).toInt()) : QDate();
    const bool usable = named.isValid() && (!modified.isValid() || named <= modified.date().addDays(1));
    if (usable && !match.captured(5).isEmpty()) {
        taken.clock = QDateTime(named, QTime(match.captured(5).toInt(), match.captured(6).toInt(), match.captured(7).toInt()), QTimeZone::UTC);
    } else if (usable && named != modified.date()) {
        taken.clock = QDateTime(named, QTime(0, 0), QTimeZone::UTC);
        taken.hasTime = false;
    } else if (modified.isValid()) {
        taken.clock = QDateTime(modified.date(), modified.time(), QTimeZone::UTC);
        taken.utcOffset = modified.offsetFromUtc();
        taken.zoneName = modified.timeZoneAbbreviation();
    }
    return taken;
}
}
