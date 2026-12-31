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

    KFileItemList items;
    items.reserve(urls.size());
    for (const QUrl &url : urls) {
        items << KFileItem(url);
    }

    // Newest first
    std::stable_sort(items.begin(), items.end(), [](const KFileItem &a, const KFileItem &b) {
        return a.time(KFileItem::ModificationTime) > b.time(KFileItem::ModificationTime);
    });

    beginResetModel();
    m_fileItems = items;
    endResetModel();
    Q_EMIT urlsChanged();
}

QVariant GalleryUrlListModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::ParentIsInvalid | CheckIndexOption::IndexIsValid)) {
        return {};
    }
    return dataFromFileItem(m_fileItems.at(index.row()), role);
}

int GalleryUrlListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_fileItems.size();
}
