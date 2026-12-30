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

private:
    void checkAvailability();
    QThreadPool m_pool;
    std::atomic_bool m_cancel{false};
    bool m_running = false;
    int m_processed = 0;
    int m_total = 0;
    bool m_available = false;
    QString m_status;
};
