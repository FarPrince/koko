/*
 * SPDX-FileCopyrightText: (C) 2015 Vishesh Handa <vhanda@kde.org>
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "filesystemimagefetcher.h"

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

    for (const QString &folder : std::as_const(m_folders)) {
        QDirIterator it(folder, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            if (m_cancelled && m_cancelled->load()) {
                return;
            }
            const QString filePath = it.next();
            const auto fileInfo = it.fileInfo();

            if (fileInfo.isDir()) {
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
