/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "faceindexer.h"

#include "facedetector.h"
#include "facestorage.h"

#include "../models/imagestorage.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QImageReader>
#include <QQmlEngine>

FaceScanRunnable::FaceScanRunnable(const QStringList &paths, std::atomic_bool *cancel)
    : m_paths(paths)
    , m_cancel(cancel)
{
    setAutoDelete(false); // owned by FaceIndexer's connections via deleteLater
}

void FaceScanRunnable::run()
{
    // One detector for the whole batch: model loading is expensive and detectors are not thread safe.
    std::unique_ptr<FaceDetector> detector = FaceDetector::create();
    if (!detector->isAvailable()) {
        Q_EMIT unavailable(detector->errorString());
        Q_EMIT finished();
        return;
    }

    FaceStorage *storage = FaceStorage::instance();
    int done = 0;
    for (const QString &path : std::as_const(m_paths)) {
        if (m_cancel->load()) {
            break;
        }
        if (!storage->isScanned(path) && QFileInfo::exists(path)) {
            QImageReader reader(path);
            reader.setAutoTransformEnabled(true);
            const QSize size = reader.size();
            if (size.isValid() && qMax(size.width(), size.height()) > 2048) {
                reader.setScaledSize(size.scaled(2048, 2048, Qt::KeepAspectRatio));
            }
            const QImage image = reader.read();
            if (!image.isNull()) {
                storage->storeImageFaces(path, detector->detect(image));
            } else {
                // Unreadable (e.g. a video): mark as scanned so we don't retry every start
                storage->storeImageFaces(path, {});
            }
        }
        Q_EMIT progress(++done);
    }
    Q_EMIT finished();
}

FaceIndexer::FaceIndexer(QObject *parent)
    : QObject(parent)
{
    m_pool.setMaxThreadCount(1);
    checkAvailability();
}

FaceIndexer::~FaceIndexer()
{
    m_cancel = true;
    m_pool.waitForDone();
}

FaceIndexer *FaceIndexer::instance()
{
    static FaceIndexer *s = new FaceIndexer();
    return s;
}

FaceIndexer *FaceIndexer::create(QQmlEngine *, QJSEngine *)
{
    FaceIndexer *i = instance();
    QJSEngine::setObjectOwnership(i, QJSEngine::CppOwnership);
    return i;
}

QString FaceIndexer::modelDirectory() const
{
    return FaceDetector::modelDirectory();
}

bool FaceIndexer::canDownloadModels() const
{
    return FaceDetector::openCvSupport();
}

static const QStringList s_modelUrls = {
    QStringLiteral("https://github.com/opencv/opencv_zoo/raw/main/models/face_detection_yunet/face_detection_yunet_2023mar.onnx"),
    QStringLiteral("https://github.com/opencv/opencv_zoo/raw/main/models/face_recognition_sface/face_recognition_sface_2021dec.onnx"),
};

void FaceIndexer::downloadModels()
{
    if (m_downloading || !canDownloadModels()) {
        return;
    }
    if (!QDir().mkpath(FaceDetector::modelDirectory())) {
        m_downloadError = tr("Could not create %1").arg(FaceDetector::modelDirectory());
        Q_EMIT downloadChanged();
        return;
    }
    if (!m_nam) {
        m_nam = new QNetworkAccessManager(this);
    }
    m_downloadQueue.clear();
    for (const QString &url : s_modelUrls) {
        if (!QFileInfo::exists(FaceDetector::modelDirectory() + QLatin1Char('/') + QUrl(url).fileName())) {
            m_downloadQueue << url;
        }
    }
    m_downloadTotal = m_downloadQueue.size();
    m_downloadError.clear();
    m_downloadProgress = 0;
    m_downloading = m_downloadTotal > 0;
    Q_EMIT downloadChanged();
    downloadNext();
}

void FaceIndexer::downloadNext()
{
    if (m_downloadQueue.isEmpty()) {
        m_downloading = false;
        m_downloadProgress = 1;
        Q_EMIT downloadChanged();
        checkAvailability();
        if (m_available) {
            start();
        }
        return;
    }
    const QUrl url(m_downloadQueue.takeFirst());
    const QString target = FaceDetector::modelDirectory() + QLatin1Char('/') + url.fileName();
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    auto *reply = m_nam->get(request);
    const int done = m_downloadTotal - m_downloadQueue.size() - 1;
    connect(reply, &QNetworkReply::downloadProgress, this, [this, done](qint64 received, qint64 total) {
        const qreal part = total > 0 ? qreal(received) / total : 0;
        m_downloadProgress = (done + part) / m_downloadTotal;
        Q_EMIT downloadChanged();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, target]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            m_downloadError = tr("Download failed: %1").arg(reply->errorString());
            m_downloading = false;
            m_downloadQueue.clear();
            Q_EMIT downloadChanged();
            return;
        }
        QFile file(target + QStringLiteral(".part"));
        if (!file.open(QIODevice::WriteOnly) || file.write(reply->readAll()) < 0) {
            m_downloadError = tr("Could not write %1").arg(target);
            m_downloading = false;
            m_downloadQueue.clear();
            Q_EMIT downloadChanged();
            return;
        }
        file.close();
        QFile::remove(target);
        file.rename(target);
        downloadNext();
    });
}

void FaceIndexer::checkAvailability()
{
    bool available = false;
    QString status;
    if (!FaceDetector::openCvSupport()) {
        status = tr("Koko was built without OpenCV, so face recognition is disabled.");
    } else if (!QFileInfo::exists(FaceDetector::detectorModelFile()) || !QFileInfo::exists(FaceDetector::recognizerModelFile())) {
        status = tr("Face models not found. Download them into %1 (see src/faces/README.md).").arg(FaceDetector::modelDirectory());
    } else {
        available = true;
    }
    if (available != m_available || status != m_status) {
        m_available = available;
        m_status = status;
        Q_EMIT availableChanged();
    }
}

void FaceIndexer::start()
{
    const QStringList all = ImageStorage::instance()->allImages();
    scan(all);
}

void FaceIndexer::scan(const QStringList &paths)
{
    checkAvailability();
    if (!m_available || m_running || paths.isEmpty()) {
        return;
    }

    FaceStorage *storage = FaceStorage::instance();
    QStringList pending;
    for (const QString &p : paths) {
        if (!storage->isScanned(p)) {
            pending << p;
        }
    }
    if (pending.isEmpty()) {
        return;
    }

    m_cancel = false;
    m_running = true;
    m_processed = 0;
    m_total = pending.size();
    Q_EMIT runningChanged();
    Q_EMIT progressChanged();

    auto *runnable = new FaceScanRunnable(pending, &m_cancel);
    connect(runnable, &FaceScanRunnable::progress, this, [this](int done) {
        m_processed = done;
        Q_EMIT progressChanged();
    });
    connect(runnable, &FaceScanRunnable::unavailable, this, [this](const QString &reason) {
        m_status = reason;
        m_available = false;
        Q_EMIT availableChanged();
    });
    connect(runnable, &FaceScanRunnable::finished, this, [this, runnable]() {
        m_running = false;
        Q_EMIT runningChanged();
        runnable->deleteLater();
    });
    m_pool.start(runnable);
}

void FaceIndexer::cancel()
{
    m_cancel = true;
}

void FaceIndexer::rescanAll()
{
    if (m_running) {
        return;
    }
    FaceStorage::instance()->clearAll();
    start();
}
