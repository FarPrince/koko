/*
 *  SPDX-FileCopyrightText: 2026 FarPrince
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QDir>
#include <QStringList>

/*!
 * Which files belong to the gallery. A path is judged by the closest folder above it that
 * is listed: it is shown if that folder is one of the roots, hidden if it was removed.
 * Hidden subfolders are included, except the ones holding trash, caches and old copies.
 */
namespace LibraryPaths
{
inline bool isUnder(const QString &path, const QString &folder)
{
    const QString base = QDir::cleanPath(folder);
    return path == base || path.startsWith(base.endsWith(QLatin1Char('/')) ? base : base + QLatin1Char('/'));
}

inline qsizetype closestMatch(const QString &path, const QStringList &folders)
{
    qsizetype best = -1;
    for (const QString &folder : folders) {
        if (!folder.isEmpty() && isUnder(path, folder)) {
            best = qMax(best, QDir::cleanPath(folder).size());
        }
    }
    return best;
}

// Folders that would fill the gallery with thumbnails, deleted pictures and app data
inline bool isJunkFolder(QStringView name)
{
    static const QLatin1String names[] = {
        QLatin1String(".thumbnails"),
        QLatin1String(".thumbcache"),
        QLatin1String(".thumb"),
        QLatin1String(".@__thumb"),
        QLatin1String(".cache"),
        QLatin1String(".config"),
        QLatin1String(".local"),
        QLatin1String(".var"),
        QLatin1String(".stversions"),
    };
    for (const QLatin1String &junk : names) {
        if (name.compare(junk, Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    // .Trash, .Trash-1000, .Trashes, .trashed-...
    return name.startsWith(QLatin1String(".trash"), Qt::CaseInsensitive);
}

inline bool contains(const QString &path, const QStringList &roots, const QStringList &removed)
{
    const qsizetype included = closestMatch(path, roots);
    if (included < 0 || included <= closestMatch(path, removed)) {
        return false;
    }
    // Only folders below the listed one count, so a junk folder can still be added by hand
    QList<QStringView> below = QStringView(path).mid(included).split(QLatin1Char('/'), Qt::SkipEmptyParts);
    if (!below.isEmpty()) {
        below.removeLast(); // the file itself
    }
    for (const QStringView &name : std::as_const(below)) {
        if (isJunkFolder(name)) {
            return false;
        }
    }
    return true;
}

/*!
 * The listed folder a shown file hangs under: the outermost root that reaches it without a
 * removed folder in between. Empty if the file is not shown.
 */
inline QString topFolder(const QString &path, const QStringList &roots, const QStringList &removed)
{
    QString top;
    const qsizetype hidden = closestMatch(path, removed);
    for (const QString &root : roots) {
        if (root.isEmpty() || !isUnder(path, root)) {
            continue;
        }
        const QString clean = QDir::cleanPath(root);
        if (clean.size() > hidden && (top.isEmpty() || clean.size() < top.size())) {
            top = clean;
        }
    }
    return top;
}

inline void add(const QString &folder, const QStringList &defaultRoots, QStringList &added, QStringList &removed)
{
    const QString path = QDir::cleanPath(folder);
    removed.removeIf([&path](const QString &entry) {
        return isUnder(entry, path);
    });
    // A probe inside the folder tells whether it is already covered
    if (!contains(path + QLatin1String("/x"), defaultRoots + added, removed)) {
        added << path;
    }
}

inline void remove(const QString &folder, const QStringList &defaultRoots, QStringList &added, QStringList &removed)
{
    const QString path = QDir::cleanPath(folder);
    const auto below = [&path](const QString &entry) {
        return isUnder(entry, path);
    };
    added.removeIf(below);
    removed.removeIf(below);
    if (contains(path + QLatin1String("/x"), defaultRoots + added, removed)) {
        removed << path;
    }
}
}
