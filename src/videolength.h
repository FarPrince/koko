/*
 * SPDX-FileCopyrightText: 2027 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QObject>
#include <QString>
#include <QUrl>
#include <qqmlregistration.h>

/*!
 * How long a video is, for the badge on its tile. Read from the file's index in the background: a
 * media player for every tile made scrolling past videos slow. Knows the MP4 family (also MOV and
 * 3GP); for others `unknown` becomes true.
 */
class VideoLength : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(qint64 milliseconds READ milliseconds NOTIFY changed)
    Q_PROPERTY(bool unknown READ unknown NOTIFY changed)

public:
    using QObject::QObject;

    QUrl source() const;
    void setSource(const QUrl &source);
    qint64 milliseconds() const;
    bool unknown() const;

    /// In milliseconds, 0 if the file is not of a known kind
    static qint64 read(const QString &path);

Q_SIGNALS:
    void sourceChanged();
    void changed();

private:
    void setLength(qint64 milliseconds);

    QUrl m_source;
    qint64 m_milliseconds = -1; // not read yet
};
