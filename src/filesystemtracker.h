/*
 * SPDX-FileCopyrightText: (C) 2014 Vishesh Handa <vhanda@kde.org>
 * SPDX-FileCopyrightText: (C) 2017 Atul Sharma <atulsharma406@gmail.com>
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#ifndef FILESYSTEMTRACKER_H
#define FILESYSTEMTRACKER_H

#include <QObject>
#include <QSet>

#include <atomic>

class FileSystemTracker : public QObject
{
    Q_OBJECT

public:
    explicit FileSystemTracker(QObject *parent = nullptr);
    virtual ~FileSystemTracker();

    // Sets the folders to index and hidden ones, then rescans everything
    // stored: the pictures already in the image database; anything else found is read (again)
    void setLibrary(const QStringList &roots, const QStringList &removed, const QSet<QString> &stored);
    // Safe to call from another thread; ends a running scan without removing anything
    void cancel()
    {
        m_cancelled = true;
    }

    void setSubFolder(const QString &folder);
    void reindexSubFolder();

    void setupDb();

signals:
    void imageAdded(const QString &filePath);
    void imageRemoved(const QString &filePath);
    void initialScanComplete();
    void scanStarted();
    void subFolderChanged();

protected:
    void removeFile(const QString &filePath);

private slots:
    void slotNewFiles(const QStringList &files);
    void slotImageResult(const QString &filePath);

private:
    void scan(const QStringList &folders, const QString &scope);
    void slotFetchFinished(const QString &scope);

private:
    QStringList m_roots;
    QStringList m_removed;
    QSet<QString> m_stored;
    std::atomic_bool m_cancelled = false;
    QString m_subFolder;
    QSet<QString> m_filePaths;
};

#endif
