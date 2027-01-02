/*
 *  SPDX-FileCopyrightText: 2025 Oliver Beard <olib141@outlook.com>
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QSortFilterProxyModel>
#include <QUrl>
#include <qqmlregistration.h>

/*!
 * A model which filters the source model to only images
 */
class MediaViewFilterModel : public QSortFilterProxyModel
{
    Q_OBJECT
    QML_ELEMENT

public:
    explicit MediaViewFilterModel(QObject *parent = nullptr);

    //! Row showing \a url, or -1
    Q_INVOKABLE int rowForUrl(const QUrl &url) const;

protected:
    bool filterAcceptsRow(int source_row, const QModelIndex &source_parent) const override;
};
