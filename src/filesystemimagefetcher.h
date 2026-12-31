/*
 * SPDX-FileCopyrightText: (C) 2012-2015 Vishesh Handa <vhanda@kde.org>
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#ifndef FILESYSTEMIMAGEFETCHER_H
#define FILESYSTEMIMAGEFETCHER_H

#include <QObject>
#include <QStringList>

#include <atomic>

class FileSystemImageFetcher : public QObject
{
    Q_OBJECT
public:
    explicit FileSystemImageFetcher(const QStringList &folders, const std::atomic_bool *cancelled = nullptr, QObject *parent = nullptr);
    void fetch();

signals:
    void imageResult(const QString &filePath);
    void finished();

private slots:
    void slotProcess();

private:
    QStringList m_folders;
    const std::atomic_bool *m_cancelled;
};

#endif // FILESYSTEMIMAGEFETCHER_H
