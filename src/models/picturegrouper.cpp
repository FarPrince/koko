/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "picturegrouper.h"

#include "imagestorage.h"

#include <QDate>
#include <QDateTime>
#include <QHash>
#include <QLocale>
#include <QMimeDatabase>
#include <QUrl>

#include <KLocalizedString>

PictureGrouper::PictureGrouper(QObject *parent)
    : QObject(parent)
{
    m_timer.setSingleShot(true);
    m_timer.setInterval(0);
    connect(&m_timer, &QTimer::timeout, this, &PictureGrouper::rebuild);
}

QAbstractItemModel *PictureGrouper::model() const
{
    return m_model;
}

void PictureGrouper::setModel(QAbstractItemModel *model)
{
    if (m_model == model) {
        return;
    }
    if (m_model) {
        disconnect(m_model, nullptr, this, nullptr);
    }
    m_model = model;
    if (m_model) {
        connect(m_model, &QAbstractItemModel::modelReset, this, &PictureGrouper::scheduleRebuild);
        connect(m_model, &QAbstractItemModel::layoutChanged, this, &PictureGrouper::scheduleRebuild);
        connect(m_model, &QAbstractItemModel::rowsInserted, this, &PictureGrouper::scheduleRebuild);
        connect(m_model, &QAbstractItemModel::rowsRemoved, this, &PictureGrouper::scheduleRebuild);
        connect(m_model, &QAbstractItemModel::rowsMoved, this, &PictureGrouper::scheduleRebuild);
    }
    Q_EMIT modelChanged();
    rebuild();
}

QVariantList PictureGrouper::groups() const
{
    return m_groups;
}

void PictureGrouper::scheduleRebuild()
{
    m_timer.start();
}

int PictureGrouper::roleForName(const QByteArray &name) const
{
    if (!m_model) {
        return -1;
    }
    return m_model->roleNames().key(name, -1);
}

static QString dayTitle(const QDate &date)
{
    const QDate today = QDate::currentDate();
    if (!date.isValid()) {
        return i18nc("@title:group Pictures without a date", "Unknown date");
    }
    if (date == today) {
        return i18nc("@title:group", "Today");
    }
    if (date == today.addDays(-1)) {
        return i18nc("@title:group", "Yesterday");
    }
    const QLocale locale;
    if (date.year() == today.year()) {
        return locale.toString(date, i18nc("@item:intext date format without year, see QDate::toString", "dddd, MMMM d"));
    }
    return locale.toString(date, i18nc("@item:intext date format with year, see QDate::toString", "dddd, MMMM d, yyyy"));
}

void PictureGrouper::rebuild()
{
    QVariantList groups;

    if (m_model) {
        const int dateRole = roleForName("modified");
        const int placeRole = roleForName("place");
        const int rows = m_model->rowCount();

        int first = 0;
        QDate current;
        QHash<QString, int> places;

        auto flush = [&](int endRow) {
            if (endRow <= first) {
                return;
            }
            QString place;
            int best = 0;
            for (auto it = places.cbegin(); it != places.cend(); ++it) {
                if (it.value() > best || (it.value() == best && it.key() < place)) {
                    best = it.value();
                    place = it.key();
                }
            }
            QVariantMap group;
            group[QStringLiteral("title")] = dayTitle(current);
            group[QStringLiteral("place")] = place;
            group[QStringLiteral("date")] = current;
            group[QStringLiteral("first")] = first;
            group[QStringLiteral("count")] = endRow - first;
            groups << group;
        };

        for (int row = 0; row < rows; ++row) {
            const QModelIndex index = m_model->index(row, 0);
            const QDate date = dateRole >= 0 ? m_model->data(index, dateRole).toDateTime().date() : QDate();
            if (row == 0) {
                current = date;
            } else if (date != current) {
                flush(row);
                first = row;
                current = date;
                places.clear();
            }
            if (placeRole >= 0) {
                const QString place = m_model->data(index, placeRole).toString();
                if (!place.isEmpty()) {
                    places[place]++;
                }
            }
        }
        flush(rows);
    }

    m_groups = groups;
    Q_EMIT groupsChanged();
}

// By name only. Asking the model for the type opens the file, which scrolling would wait for.
static bool isVideo(const QUrl &url)
{
    return QMimeDatabase().mimeTypeForFile(url.fileName(), QMimeDatabase::MatchExtension).name().startsWith(QLatin1String("video/"));
}

// See PictureProvider. Files elsewhere are left to the thumbnails of KIO.
static QString pictureSource(const QUrl &url)
{
    if (!url.isLocalFile() || isVideo(url)) {
        return {};
    }
    const QByteArray id = url.toLocalFile().toUtf8().toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
    return QStringLiteral("image://picture/") + QLatin1String(id);
}

QVariantMap PictureGrouper::itemData(int row) const
{
    QVariantMap map;
    if (!m_model || row < 0 || row >= m_model->rowCount()) {
        return map;
    }
    // Only what a tile shows: some of the other roles look at the disk
    const QModelIndex index = m_model->index(row, 0);
    for (const char *name : {"url", "fileItem", "favorite", "durationText"}) {
        const int role = roleForName(name);
        if (role >= 0) {
            map.insert(QLatin1String(name), m_model->data(index, role));
        }
    }
    const QUrl url = map.value(QStringLiteral("url")).toUrl();
    map.insert(QStringLiteral("isVideo"), isVideo(url));
    map.insert(QStringLiteral("picture"), pictureSource(url));
    return map;
}

void PictureGrouper::learnShape(const QUrl &url, int width, int height)
{
    if (ImageStorage::instance()->learnShape(url.toLocalFile(), width, height)) {
        Q_EMIT shapesChanged();
    }
}

QVariantList PictureGrouper::aspects(int first, int count) const
{
    QVariantList list;
    if (!m_model) {
        return list;
    }
    const int aspectRole = roleForName("aspect");
    const int urlRole = roleForName("url");
    list.reserve(count);
    for (int row = first; row < first + count; ++row) {
        const QModelIndex index = m_model->index(row, 0);
        double aspect = aspectRole >= 0 ? m_model->data(index, aspectRole).toDouble() : 0;
        if (aspect <= 0) {
            aspect = urlRole >= 0 && isVideo(m_model->data(index, urlRole).toUrl()) ? 16.0 / 9.0 : 4.0 / 3.0;
        }
        list << aspect;
    }
    return list;
}
