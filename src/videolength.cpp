/*
 * SPDX-FileCopyrightText: 2027 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "videolength.h"

#include <QCoreApplication>
#include <QFile>
#include <QHash>
#include <QPointer>
#include <QThreadPool>
#include <QtEndian>

QUrl VideoLength::source() const
{
    return m_source;
}

qint64 VideoLength::milliseconds() const
{
    return qMax<qint64>(0, m_milliseconds);
}

bool VideoLength::unknown() const
{
    return m_milliseconds == 0;
}

void VideoLength::setLength(qint64 milliseconds)
{
    if (m_milliseconds != milliseconds) {
        m_milliseconds = milliseconds;
        Q_EMIT changed();
    }
}

void VideoLength::setSource(const QUrl &source)
{
    if (m_source == source) {
        return;
    }
    m_source = source;
    Q_EMIT sourceChanged();

    static QHash<QUrl, qint64> known; // main thread only
    const auto it = known.constFind(source);
    setLength(it != known.cend() ? it.value() : -1);
    if (it != known.cend() || source.isEmpty()) {
        return;
    }
    QThreadPool::globalInstance()->start([self = QPointer(this), source] {
        const qint64 length = read(source.toLocalFile());
        QMetaObject::invokeMethod(QCoreApplication::instance(), [self, source, length] {
            known.insert(source, length);
            if (self && self->m_source == source) {
                self->setLength(length);
            }
        });
    });
}

qint64 VideoLength::read(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return 0;
    }
    // The file is a row of boxes: a size, a name of four letters, and the contents. The length is
    // in the box "mvhd", inside "moov".
    qint64 end = file.size();
    qint64 at = 0;
    for (int boxes = 0; at + 8 <= end && boxes < 1000; ++boxes) {
        if (!file.seek(at)) {
            return 0;
        }
        const QByteArray head = file.read(16);
        if (head.size() < 8) {
            return 0;
        }
        quint64 size = qFromBigEndian<quint32>(head.constData());
        const QByteArray name = head.mid(4, 4);
        qint64 headSize = 8;
        if (size == 1 && head.size() == 16) {
            size = qFromBigEndian<quint64>(head.constData() + 8);
            headSize = 16;
        } else if (size == 0) {
            size = quint64(end - at); // up to the end
        }
        if (size < quint64(headSize) || size > quint64(end - at)) {
            return 0;
        }
        if (name == "moov") {
            end = at + qint64(size);
            at += headSize;
            continue;
        }
        if (name == "mvhd") {
            file.seek(at + headSize);
            const QByteArray box = file.read(32);
            if (box.size() < 32) {
                return 0;
            }
            const bool wide = box.at(0) == 1;
            const quint32 perSecond = qFromBigEndian<quint32>(box.constData() + (wide ? 20 : 12));
            const quint64 length = wide ? qFromBigEndian<quint64>(box.constData() + 24) : qFromBigEndian<quint32>(box.constData() + 16);
            return perSecond > 0 ? qint64(double(length) / perSecond * 1000) : 0;
        }
        at += qint64(size);
    }
    return 0;
}

#include "moc_videolength.cpp"
