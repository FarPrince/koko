/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QDateTime>
#include <QList>
#include <QUrl>
#include <qqmlregistration.h>

#include <KFileItem>

#include "abstractgallerymodel.h"

/*!
 * Flat model of a list of file URLs (images chosen elsewhere, e.g. photos of a
 * place on the map, or the pictures inside a folder), newest first.
 */
class GalleryUrlListModel : public AbstractGalleryModel
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QList<QUrl> urls READ urls WRITE setUrls NOTIFY urlsChanged)
    Q_PROPERTY(QString heading READ title WRITE setTitle NOTIFY titleChanged)

public:
    explicit GalleryUrlListModel(QObject *parent = nullptr);

    QString title() const override;
    void setTitle(const QString &title);

    QList<QUrl> urls() const;
    void setUrls(const QList<QUrl> &urls);

    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    int rowCount(const QModelIndex &parent = {}) const override;

Q_SIGNALS:
    void urlsChanged();

private:
    QString m_title;
    KFileItemList m_fileItems;
    QList<QDateTime> m_dates; // when each was taken
    QList<QUrl> m_source;
};
