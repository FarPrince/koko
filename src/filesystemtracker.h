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

class FileSystemTracker : public QObject
{
    Q_OBJECT

public:
    explicit FileSystemTracker(QObject *parent = nullptr);
    virtual ~FileSystemTracker();

    // Sets the folders to index and hidden ones, then rescans everything
    void setLibrary(const QStringList &roots, const QStringList &removed);

    void setSubFolder(const QString &folder);
    void reindexSubFolder();

    void setupDb();

signals:
    void imageAdded(const QString &filePath);
    void imageRemoved(const QString &filePath);
    void initialScanComplete();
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
    QString m_subFolder;
    QSet<QString> m_filePaths;
};

#endif
