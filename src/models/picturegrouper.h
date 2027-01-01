/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QAbstractItemModel>
#include <QPointer>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <qqmlregistration.h>

/*!
 * Groups the (already sorted) rows of any gallery model by calendar day.
 *
 * Dates come from the "modified" role (GalleryAllImagesModel maps this to the
 * capture date). If the model has a "place" role, the most common place of a
 * day is exposed as the group's location. Works with a GallerySortFilterProxyModel
 * as the source, so group rows are proxy rows.
 */
class PictureGrouper : public QObject
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QAbstractItemModel *model READ model WRITE setModel NOTIFY modelChanged)
    /*! List of {title, place, date, first, count}. first/count are row ranges in model. */
    Q_PROPERTY(QVariantList groups READ groups NOTIFY groupsChanged)

public:
    explicit PictureGrouper(QObject *parent = nullptr);

    QAbstractItemModel *model() const;
    void setModel(QAbstractItemModel *model);

    QVariantList groups() const;

    /*! All role values of a row keyed by role name,. */
    Q_INVOKABLE QVariantMap itemData(int row) const;
    /*! Width / height of rows [first, first + count), with a guess where unknown. */
    Q_INVOKABLE QVariantList aspects(int first, int count) const;

    //! What a tile turned out to show, so that it gets a tile of that shape
    Q_INVOKABLE void learnShape(const QUrl &url, int width, int height);

Q_SIGNALS:
    void shapesChanged();
    void modelChanged();
    void groupsChanged();

private:
    void scheduleRebuild();
    void rebuild();
    int roleForName(const QByteArray &name) const;

    QPointer<QAbstractItemModel> m_model;
    QVariantList m_groups;
    QTimer m_timer;
};
