/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QObject>
#include <QRunnable>
#include <QStringList>
#include <QThreadPool>
#include <QtQml/qqmlregistration.h>
#include <atomic>

class QNetworkAccessManager;
class QQmlEngine;
class QJSEngine;

/*! Background runnable: detects faces in a list of images and stores them. */
class FaceScanRunnable : public QObject, public QRunnable
{
    Q_OBJECT
public:
    FaceScanRunnable(const QStringList &paths, std::atomic_bool *cancel);
    void run() override;

Q_SIGNALS:
    void progress(int done);
    void unavailable(const QString &reason);
    void finished();

private:
    QStringList m_paths;
    std::atomic_bool *m_cancel;
};

/*! Schedules face scanning of all indexed images. Exposed to QML as the singleton `FaceIndexer`. */
class FaceIndexer : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(int processed READ processed NOTIFY progressChanged)
    Q_PROPERTY(int total READ total NOTIFY progressChanged)
    /*! False when built without OpenCV or models are missing. */
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY availableChanged)
    Q_PROPERTY(QString modelDirectory READ modelDirectory CONSTANT)
    /*! True when Koko was built with OpenCV, so downloading the models makes sense. */
    Q_PROPERTY(bool canDownloadModels READ canDownloadModels CONSTANT)
    Q_PROPERTY(bool downloading READ downloading NOTIFY downloadChanged)
    /*! 0..1 */
    Q_PROPERTY(qreal downloadProgress READ downloadProgress NOTIFY downloadChanged)
    Q_PROPERTY(QString downloadError READ downloadError NOTIFY downloadChanged)

public:
    explicit FaceIndexer(QObject *parent = nullptr);
    ~FaceIndexer() override;
    static FaceIndexer *instance();
    static FaceIndexer *create(QQmlEngine *, QJSEngine *);

    bool running() const { return m_running; }
    int processed() const { return m_processed; }
    int total() const { return m_total; }
    bool available() const { return m_available; }
    QString statusMessage() const { return m_status; }
    QString modelDirectory() const;
    bool canDownloadModels() const;
    bool downloading() const { return m_downloading; }
    qreal downloadProgress() const { return m_downloadProgress; }
    QString downloadError() const { return m_downloadError; }

    /*! Downloads the two OpenCV Zoo model files into modelDirectory(). Only call this when the user asked for it. */
    Q_INVOKABLE void downloadModels();

    /*! Scans every image known to ImageStorage that has not been scanned yet. */
    Q_INVOKABLE void start();
    /*! Scans only the given files. */
    Q_INVOKABLE void scan(const QStringList &paths);
    Q_INVOKABLE void cancel();
    /*! Drops all results and scans everything again. */
    Q_INVOKABLE void rescanAll();

Q_SIGNALS:
    void runningChanged();
    void progressChanged();
    void availableChanged();
    void downloadChanged();

private:
    void checkAvailability();
    void downloadNext();
    QNetworkAccessManager *m_nam = nullptr;
    QStringList m_downloadQueue;
    int m_downloadTotal = 0;
    bool m_downloading = false;
    qreal m_downloadProgress = 0;
    QString m_downloadError;
    QThreadPool m_pool;
    std::atomic_bool m_cancel{false};
    bool m_running = false;
    int m_processed = 0;
    int m_total = 0;
    bool m_available = false;
    QString m_status;
};
