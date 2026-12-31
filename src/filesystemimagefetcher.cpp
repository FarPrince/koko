/*
 * SPDX-FileCopyrightText: (C) 2015 Vishesh Handa <vhanda@kde.org>
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "filesystemimagefetcher.h"
#include "librarypaths.h"

#include <QDirIterator>
#include <QMimeDatabase>
#include <QTimer>
#include <array>

using namespace Qt::StringLiterals;

FileSystemImageFetcher::FileSystemImageFetcher(const QStringList &folders, const std::atomic_bool *cancelled, QObject *parent)
    : QObject(parent)
    , m_folders(folders)
    , m_cancelled(cancelled)
{
}

void FileSystemImageFetcher::fetch()
{
    QTimer::singleShot(0, this, &FileSystemImageFetcher::slotProcess);
}

void FileSystemImageFetcher::slotProcess()
{
    QMimeDatabase db;

    // Walked by hand, to go into hidden folders but not into the junk ones
    QStringList pending = m_folders;
    while (!pending.isEmpty()) {
        QDirIterator it(pending.takeLast(), QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot);
        while (it.hasNext()) {
            if (m_cancelled && m_cancelled->load()) {
                return;
            }
            const QString filePath = it.next();
            const auto fileInfo = it.fileInfo();

            if (fileInfo.isDir()) {
                if (!fileInfo.isSymLink() && !LibraryPaths::isJunkFolder(it.fileName())) {
                    pending << filePath;
                }
                continue;
            }
            // Hidden files are leftovers such as ._ copies and .trashed- photos
            if (fileInfo.isHidden()) {
                continue;
            }

            const auto mimetype = db.mimeTypeForFile(filePath, QMimeDatabase::MatchMode::MatchExtension).name();
            if (mimetype.startsWith("image/"_L1) || mimetype.startsWith("video/"_L1)) {
                Q_EMIT imageResult(filePath);
            }
        }
    }

    Q_EMIT finished();
}
