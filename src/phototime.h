// SPDX-FileCopyrightText: 2026 FarPrince
// SPDX-License-Identifier: LGPL-2.0-or-later

#pragma once

#include <QDateTime>
#include <QLocale>
#include <QString>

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
inline QString format(const QDateTime &dateTime, std::optional<int> utcOffset, const QString &zoneName = {})
{
    const QLocale locale;
    QString text = locale.toString(dateTime.date(), QLocale::LongFormat) + QLatin1Char(' ') + locale.toString(dateTime.time(), QLocale::ShortFormat);
    if (utcOffset) {
        text += QLatin1Char(' ') + (zoneName.isEmpty() ? utcOffsetName(*utcOffset) : zoneName);
    }
    return text;
}
}
