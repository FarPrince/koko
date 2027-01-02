/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "galleryurllistmodel.h"

#include <algorithm>

#include <KLocalizedString>

GalleryUrlListModel::GalleryUrlListModel(QObject *parent)
    : AbstractGalleryModel(parent)
{
}

QString GalleryUrlListModel::title() const
{
    return m_title.isEmpty() ? i18nc("@title", "Pictures") : m_title;
}

void GalleryUrlListModel::setTitle(const QString &title)
{
    if (m_title == title) {
        return;
    }
    m_title = title;
    Q_EMIT titleChanged();
}

QList<QUrl> GalleryUrlListModel::urls() const
{
    QList<QUrl> result;
    result.reserve(m_fileItems.size());
    for (const KFileItem &item : m_fileItems) {
        result << item.url();
    }
    return result;
}

void GalleryUrlListModel::setUrls(const QList<QUrl> &urls)
{
    if (urls == m_source) {
        return;
    }
    m_source = urls;

    // The dates are known from the library. Asking each file would look at the disk thousands of
    // times before a folder could open.
    QList<std::pair<QDateTime, KFileItem>> items;
    items.reserve(urls.size());
    for (const QUrl &url : urls) {
        const KFileItem item(url);
        items.emplace_back(dataFromFileItem(item, ModifiedRole).toDateTime(), item);
    }

    // Newest first
    std::stable_sort(items.begin(), items.end(), [](const auto &a, const auto &b) {
        return a.first > b.first;
    });

    beginResetModel();
    m_fileItems.clear();
    m_dates.clear();
    m_fileItems.reserve(items.size());
    m_dates.reserve(items.size());
    for (const auto &[date, item] : std::as_const(items)) {
        m_dates << date;
        m_fileItems << item;
    }
    endResetModel();
    Q_EMIT urlsChanged();
}

QVariant GalleryUrlListModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::ParentIsInvalid | CheckIndexOption::IndexIsValid)) {
        return {};
    }
    switch (role) {
    case ModifiedRole:
        return m_dates.at(index.row());
    case ItemTypeRole:
        // Only ever pictures and videos
        return ItemType::Media;
    default:
        return dataFromFileItem(m_fileItems.at(index.row()), role);
    }
}

int GalleryUrlListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_fileItems.size();
}
