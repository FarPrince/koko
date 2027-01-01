/*
 * SPDX-FileCopyrightText: (C) 2014  Vishesh Handa <me@vhanda.in>
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#ifndef PROCESSOR_H
#define PROCESSOR_H

#include <QObject>
#include <QStringList>
#include <QThreadPool>
#include <QTimer>

#include "committimer.h"
#include "reversegeocoder.h"

namespace Koko
{
class Processor : public QObject
{
    Q_OBJECT
    Q_PROPERTY(float initialProgress READ initialProgress NOTIFY initialProgressChanged)
    Q_PROPERTY(int numFiles READ numFiles NOTIFY numFilesChanged)
    Q_PROPERTY(bool finished READ finished NOTIFY finishedChanged)
    // Progress of the crawl, for the interface
    Q_PROPERTY(bool scanning READ scanning NOTIFY progressChanged)
    Q_PROPERTY(int done READ done NOTIFY progressChanged)
    Q_PROPERTY(int total READ total NOTIFY progressChanged)
public:
    explicit Processor(QObject *parent = nullptr);
    ~Processor() = default;

    // Nothing queued and nothing being read
    bool idle() const
    {
        return m_files.isEmpty() && m_running == 0;
    }
    // Drops the queue and waits for the pictures being read, so the app can close
    void stop();

    // Folders are being searched for pictures
    bool scanning() const
    {
        return m_scans > 0;
    }
    // Pictures read and to read since the reader was last idle
    int done() const
    {
        return m_done;
    }
    int total() const
    {
        return m_done + m_running + m_files.size();
    }

    float initialProgress() const;
    int numFiles() const;

    bool finished() const
    {
        return m_initialScanDone;
    }

signals:
    void initialProgressChanged();
    void numFilesChanged();
    void finishedChanged();
    void progressChanged();

public slots:
    Q_INVOKABLE void addFile(const QString &filePath);
    Q_INVOKABLE void removeFile(const QString &filePath);
    void initialScanCompleted();
    void scanStarted();

private slots:
    void process();
    void slotFinished();

private:
    // Tells the interface a few times a second at most
    void reportProgress();

    QStringList m_files;
    int m_numFiles;
    int m_running = 0;
    int m_done = 0;
    int m_scans = 0;
    QTimer m_progressTimer;

    CommitTimer m_commitTimer;
    int m_commitInterval = CommitTimer::s_firstCommit;
    ReverseGeoCoder m_geoCoder;
    bool m_initialScanDone;
    // Last, so that it waits for its jobs before the geocoder they use goes away
    QThreadPool m_pool;
};

}
#endif // PROCESSOR_H
