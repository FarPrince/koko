/*
 * SPDX-FileCopyrightText: (C) 2014  Vishesh Handa <me@vhanda.in>
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "processor.h"
#include "imageprocessorrunnable.h"
#include "imagestorage.h"

#include <QEventLoop>
#include <QFileInfo>
#include <QThread>

using namespace Koko;

Processor::Processor(QObject *parent)
    : QObject(parent)
    , m_numFiles(0)
    , m_initialScanDone(false)
{
    connect(&m_commitTimer, &CommitTimer::timeout, this, [&]() {
        ImageStorage::instance()->processImagesComplete();
        // Each commit reloads the views, which takes longer the more there is to show. Through a
        // long scan they come further and further apart.
        m_commitInterval = idle() ? CommitTimer::s_firstCommit : qMin(m_commitInterval * 2, CommitTimer::s_longestCommit);
        m_commitTimer.setInterval(m_commitInterval);
        if (idle()) {
            m_geoCoder.deinit();
            if (m_numFiles && m_initialScanDone)
                emit finishedChanged();
        }
    });

    connect(this, &Processor::numFilesChanged, &m_commitTimer, &CommitTimer::start);

    m_progressTimer.setSingleShot(true);
    m_progressTimer.setInterval(200);
    connect(&m_progressTimer, &QTimer::timeout, this, &Processor::progressChanged);

    // Leave cores free for the interface
    m_pool.setMaxThreadCount(qBound(1, QThread::idealThreadCount() - 2, 4));
    m_pool.setThreadPriority(QThread::LowPriority);
}

void Processor::addFile(const QString &filePath)
{
    if (idle()) {
        m_done = 0;
    }
    m_files << filePath;
    m_numFiles++;

    QTimer::singleShot(0, this, &Processor::process);
    emit numFilesChanged();
    reportProgress();
}

void Processor::removeFile(const QString &filePath)
{
    m_files.removeAll(filePath);
    ImageStorage::instance()->removeImage(filePath);
    m_numFiles--;

    emit numFilesChanged();
    reportProgress();
}

float Processor::initialProgress() const
{
    if (m_numFiles) {
        return 1.0f - (m_files.size() * 1.0f / m_numFiles);
    }

    return 0;
}

int Processor::numFiles() const
{
    return m_numFiles;
}

void Processor::process()
{
    while (m_running < m_pool.maxThreadCount() && !m_files.isEmpty()) {
        QString path = m_files.takeLast().replace("file://", "");

        ImageProcessorRunnable *runnable = new ImageProcessorRunnable(path, &m_geoCoder);
        connect(runnable, &ImageProcessorRunnable::finished, this, &Processor::slotFinished);

        ++m_running;
        m_pool.start(runnable);
    }
}

void Processor::stop()
{
    m_files.clear();
    m_pool.clear();
    m_pool.waitForDone();
}

void Processor::slotFinished()
{
    --m_running;
    ++m_done;
    reportProgress();
    QTimer::singleShot(0, this, &Processor::process);

    emit initialProgressChanged();
    m_commitTimer.start();
}

void Processor::reportProgress()
{
    if (!m_progressTimer.isActive()) {
        m_progressTimer.start();
    }
}

void Processor::scanStarted()
{
    ++m_scans;
    reportProgress();
}

void Processor::initialScanCompleted()
{
    m_scans = qMax(0, m_scans - 1);
    reportProgress();
    m_initialScanDone = true;
    if (m_files.isEmpty()) {
        emit finishedChanged();
    }
}
