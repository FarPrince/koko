/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QHash>
#include <QStandardPaths>

#include "kokoconfig.h"
#include "librarypaths.h"

// The gallery's folders as currently configured
namespace Library
{
inline QStringList defaultRoots()
{
    return QStandardPaths::standardLocations(QStandardPaths::PicturesLocation).mid(0, 1);
}

inline QStringList roots()
{
    return defaultRoots() + Config::self()->addedFolders();
}

inline bool contains(const QString &path)
{
    return LibraryPaths::contains(path, roots(), Config::self()->removedFolders());
}

// The same answer for many files in a row. Only a file's folder matters, so each folder is
// worked out once.
class Scope
{
public:
    bool contains(const QString &path)
    {
        const QString folder = path.left(path.lastIndexOf(QLatin1Char('/')));
        auto it = m_folders.constFind(folder);
        if (it == m_folders.constEnd()) {
            it = m_folders.insert(folder, LibraryPaths::contains(path, m_roots, m_removed));
        }
        return *it;
    }

private:
    const QStringList m_roots = roots();
    const QStringList m_removed = Config::self()->removedFolders();
    QHash<QString, bool> m_folders;
};
}
