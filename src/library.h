/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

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
}
