/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <qqmlregistration.h>

#include <KFileItem>

/*!
 * Every folder (including nested subfolders) that contains indexed pictures.
 *
 * With an empty parentFolder the model lists all folders depth first, so a view
 * can indent them using the depth role. With parentFolder set it lists only the
 * direct subfolders of that folder.
 */
class GalleryFolderTreeModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QUrl parentFolder READ parentFolder WRITE setParentFolder NOTIFY parentFolderChanged)

public:
    enum Roles {
        NameRole = Qt::UserRole + 1,
        UrlRole, // folder URL
        DepthRole,
        TotalCountRole, // pictures in the folder and all subfolders
        DirectCountRole, // pictures directly in the folder
        SubfolderCountRole, // direct subfolders
        PreviewsRole, // list of up to four KFileItem for the 2x2 mosaic
        PathRole, // local path
    };
    Q_ENUM(Roles)

    explicit GalleryFolderTreeModel(QObject *parent = nullptr);

    QUrl parentFolder() const;
    void setParentFolder(const QUrl &url);

    //! Pictures in a folder, optionally including subfolders
    Q_INVOKABLE QList<QUrl> imagesInFolder(const QUrl &folder, bool recursive) const;
    //! Folder total picture count
    Q_INVOKABLE int totalCount(const QUrl &folder) const;
    Q_INVOKABLE int subfolderCount(const QUrl &folder) const;
    //! Breadcrumb segments, each a map with name and url keys, from the top folder to \a folder
    Q_INVOKABLE QVariantList breadcrumbs(const QUrl &folder) const;

    QHash<int, QByteArray> roleNames() const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    int rowCount(const QModelIndex &parent = {}) const override;

Q_SIGNALS:
    void parentFolderChanged();

private:
    struct Folder {
        QString path;
        QString name;
        int depth = 0;
        int directCount = 0;
        int totalCount = 0;
        int subfolderCount = 0;
        QStringList previews; // up to 4 file paths
    };

    // Every model shows the same tree, only other parts of it
    struct Tree {
        QList<Folder> folders; // sorted so children directly follow their parent
        QHash<QString, QStringList> filesByFolder; // direct images, by folder path
    };
    static const Tree &tree();

    void rebuild();
    void applyFilter();

    QUrl m_parentFolder;
    QList<Folder> m_all; // as in the tree
    QList<int> m_visible; // indices into m_all
    QHash<QString, QStringList> m_filesByFolder;
};
