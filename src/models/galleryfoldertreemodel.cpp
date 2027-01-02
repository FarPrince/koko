/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "galleryfoldertreemodel.h"

#include <algorithm>

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QSet>
#include <QSqlQuery>
#include <QVariantMap>

#include "imagestorage.h"
#include "../library.h"

using namespace Qt::StringLiterals;

namespace
{
QString parentPathOf(const QString &path)
{
    const int idx = path.lastIndexOf(u'/');
    return idx <= 0 ? u"/"_s : path.left(idx);
}
}

GalleryFolderTreeModel::GalleryFolderTreeModel(QObject *parent)
    : QAbstractListModel(parent)
{
    tree(); // first, see there
    connect(ImageStorage::instance(), &ImageStorage::storageModified, this, &GalleryFolderTreeModel::rebuild);
    // Adding a folder whose pictures are already indexed changes only where the tree starts
    connect(Config::self(), &Config::AddedFoldersChanged, this, &GalleryFolderTreeModel::rebuild);
    connect(Config::self(), &Config::RemovedFoldersChanged, this, &GalleryFolderTreeModel::rebuild);
    rebuild();
}

QUrl GalleryFolderTreeModel::parentFolder() const
{
    return m_parentFolder;
}

void GalleryFolderTreeModel::setParentFolder(const QUrl &url)
{
    if (m_parentFolder == url) {
        return;
    }
    m_parentFolder = url;
    applyFilter();
    Q_EMIT parentFolderChanged();
}

QList<QUrl> GalleryFolderTreeModel::imagesInFolder(const QUrl &folder, bool recursive) const
{
    const QString base = QDir::cleanPath(folder.toLocalFile());
    QList<QUrl> result;
    if (base.isEmpty()) {
        return result;
    }

    if (!recursive) {
        for (const QString &file : m_filesByFolder.value(base)) {
            result << QUrl::fromLocalFile(file);
        }
        return result;
    }

    const QString prefix = base.endsWith(u'/') ? base : base + u'/';
    for (auto it = m_filesByFolder.constBegin(); it != m_filesByFolder.constEnd(); ++it) {
        if (it.key() == base || it.key().startsWith(prefix)) {
            for (const QString &file : it.value()) {
                result << QUrl::fromLocalFile(file);
            }
        }
    }
    return result;
}

int GalleryFolderTreeModel::totalCount(const QUrl &folder) const
{
    const QString path = QDir::cleanPath(folder.toLocalFile());
    for (const Folder &f : m_all) {
        if (f.path == path) {
            return f.totalCount;
        }
    }
    return 0;
}

int GalleryFolderTreeModel::subfolderCount(const QUrl &folder) const
{
    const QString path = QDir::cleanPath(folder.toLocalFile());
    for (const Folder &f : m_all) {
        if (f.path == path) {
            return f.subfolderCount;
        }
    }
    return 0;
}

QVariantList GalleryFolderTreeModel::breadcrumbs(const QUrl &folder) const
{
    QHash<QString, const Folder *> byPath;
    for (const Folder &f : m_all) {
        byPath.insert(f.path, &f);
    }

    QVariantList crumbs;
    QString path = QDir::cleanPath(folder.toLocalFile());
    while (byPath.contains(path)) {
        QVariantMap crumb;
        crumb.insert(u"name"_s, byPath.value(path)->name);
        crumb.insert(u"url"_s, QUrl::fromLocalFile(path));
        crumbs.prepend(crumb);
        path = parentPathOf(path);
    }
    return crumbs;
}

QHash<int, QByteArray> GalleryFolderTreeModel::roleNames() const
{
    QHash<int, QByteArray> roles = QAbstractListModel::roleNames();
    roles[NameRole] = "name";
    roles[UrlRole] = "url";
    roles[DepthRole] = "depth";
    roles[TotalCountRole] = "totalCount";
    roles[DirectCountRole] = "directCount";
    roles[SubfolderCountRole] = "subfolderCount";
    roles[PreviewsRole] = "previews";
    roles[PathRole] = "path";
    return roles;
}

QVariant GalleryFolderTreeModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::ParentIsInvalid | CheckIndexOption::IndexIsValid)) {
        return {};
    }

    const Folder &f = m_all.at(m_visible.at(index.row()));
    switch (role) {
    case Qt::DisplayRole:
    case NameRole:
        return f.name;
    case UrlRole:
        return QUrl::fromLocalFile(f.path);
    case DepthRole:
        return m_parentFolder.isEmpty() ? f.depth : 0;
    case TotalCountRole:
        return f.totalCount;
    case DirectCountRole:
        return f.directCount;
    case SubfolderCountRole:
        return f.subfolderCount;
    case PreviewsRole: {
        QVariantList list;
        for (const QString &file : f.previews) {
            list << QVariant::fromValue(KFileItem(QUrl::fromLocalFile(file)));
        }
        return list;
    }
    case PathRole:
        return f.path;
    default:
        return {};
    }
}

int GalleryFolderTreeModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_visible.size();
}

const GalleryFolderTreeModel::Tree &GalleryFolderTreeModel::tree()
{
    static Tree result;
    static bool valid = false;
    // Made before any model listens, so it is out of date before a model asks again
    static const bool listening = [] {
        const auto invalidate = [] {
            valid = false;
        };
        connect(ImageStorage::instance(), &ImageStorage::storageModified, ImageStorage::instance(), invalidate);
        connect(Config::self(), &Config::AddedFoldersChanged, Config::self(), invalidate);
        connect(Config::self(), &Config::RemovedFoldersChanged, Config::self(), invalidate);
        return true;
    }();
    Q_UNUSED(listening)
    if (valid) {
        return result;
    }
    valid = true;

    QHash<QString, Folder> folders;
    QHash<QString, QStringList> filesByFolder;
    QHash<QString, QString> tops; // by folder

    const QStringList roots = Library::roots();
    const QStringList removed = Config::self()->removedFolders();

    QSqlQuery query;
    query.exec(u"SELECT DISTINCT url FROM files"_s);
    while (query.next()) {
        const QString file = query.value(0).toString();
        const QString dir = parentPathOf(file);
        // The tree starts at the added folders themselves, never at their parents
        auto topOf = tops.constFind(dir);
        if (topOf == tops.constEnd()) {
            topOf = tops.insert(dir, LibraryPaths::topFolder(file, roots, removed));
        }
        const QString top = *topOf;
        if (top.isEmpty()) {
            continue;
        }
        filesByFolder[dir] << file;

        const QString boundary = parentPathOf(top);
        QString current = dir;
        bool direct = true;
        while (current != boundary && current != u"/"_s) {
            Folder &f = folders[current];
            if (f.path.isEmpty()) {
                f.path = current;
                f.name = QFileInfo(current).fileName();
            }
            if (direct) {
                f.directCount++;
                direct = false;
            }
            f.totalCount++;
            if (f.previews.size() < 4) {
                f.previews << file;
            }
            current = parentPathOf(current);
        }
    }

    // Subfolder counts and depths
    for (auto it = folders.begin(); it != folders.end(); ++it) {
        const QString parentPath = parentPathOf(it.key());
        if (folders.contains(parentPath)) {
            folders[parentPath].subfolderCount++;
        }
    }
    QList<Folder> sorted;
    sorted.reserve(folders.size());
    for (auto it = folders.begin(); it != folders.end(); ++it) {
        Folder f = it.value();
        int depth = 0;
        QString p = parentPathOf(f.path);
        while (folders.contains(p)) {
            depth++;
            p = parentPathOf(p);
        }
        f.depth = depth;
        sorted << f;
    }

    // Order so children directly follow their parent
    std::sort(sorted.begin(), sorted.end(), [](const Folder &a, const Folder &b) {
        const QStringList sa = a.path.split(u'/', Qt::SkipEmptyParts);
        const QStringList sb = b.path.split(u'/', Qt::SkipEmptyParts);
        const int n = std::min(sa.size(), sb.size());
        for (int i = 0; i < n; ++i) {
            const int c = sa.at(i).compare(sb.at(i), Qt::CaseInsensitive);
            if (c != 0) {
                return c < 0;
            }
        }
        return sa.size() < sb.size();
    });

    result.folders = sorted;
    result.filesByFolder = filesByFolder;
    return result;
}

void GalleryFolderTreeModel::rebuild()
{
    const Tree &current = tree();

    beginResetModel();
    m_all = current.folders;
    m_filesByFolder = current.filesByFolder;
    m_visible.clear();
    const QString parentPath = QDir::cleanPath(m_parentFolder.toLocalFile());
    for (int i = 0; i < m_all.size(); ++i) {
        if (m_parentFolder.isEmpty() || parentPathOf(m_all.at(i).path) == parentPath) {
            m_visible << i;
        }
    }
    endResetModel();
}

void GalleryFolderTreeModel::applyFilter()
{
    beginResetModel();
    m_visible.clear();
    const QString parentPath = QDir::cleanPath(m_parentFolder.toLocalFile());
    for (int i = 0; i < m_all.size(); ++i) {
        if (m_parentFolder.isEmpty() || parentPathOf(m_all.at(i).path) == parentPath) {
            m_visible << i;
        }
    }
    endResetModel();
}
