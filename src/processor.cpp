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
        if (idle()) {
            m_geoCoder.deinit();
            if (m_numFiles && m_initialScanDone)
                emit finishedChanged();
        }
    });

    connect(this, &Processor::numFilesChanged, &m_commitTimer, &CommitTimer::start);

    // Leave cores free for the interface
    m_pool.setMaxThreadCount(qBound(1, QThread::idealThreadCount() - 2, 4));
    m_pool.setThreadPriority(QThread::LowPriority);
}

void Processor::addFile(const QString &filePath)
{
    m_files << filePath;
    m_numFiles++;

    QTimer::singleShot(0, this, &Processor::process);
    emit numFilesChanged();
}

void Processor::removeFile(const QString &filePath)
{
    m_files.removeAll(filePath);
    ImageStorage::instance()->removeImage(filePath);
    m_numFiles--;

    emit numFilesChanged();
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
    QTimer::singleShot(0, this, &Processor::process);

    emit initialProgressChanged();
    m_commitTimer.start();
}

void Processor::initialScanCompleted()
{
    m_initialScanDone = true;
    if (m_files.isEmpty()) {
        emit finishedChanged();
    }
}
