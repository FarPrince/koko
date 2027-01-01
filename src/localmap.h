/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QObject>
#include <QPointer>
#include <QQuickImageProvider>
#include <QSaveFile>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

#include "vectormap.h"

#include <functional>
#include <memory>

class QNetworkAccessManager;
class QNetworkReply;
class QQmlEngine;
class QJSEngine;

/*!
 * The optional offline map: a world map down to country and region level, downloaded only when
 * asked for and then drawn on this computer.
 */
class LocalMap : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(bool downloading READ downloading NOTIFY downloadChanged)
    /*! 0..1 */
    Q_PROPERTY(qreal progress READ progress NOTIFY downloadChanged)
    Q_PROPERTY(QString error READ error NOTIFY downloadChanged)

public:
    explicit LocalMap(QObject *parent = nullptr);
    ~LocalMap() override;

    static QString path();

    bool available() const;
    bool downloading() const;
    qreal progress() const;
    QString error() const;

    Q_INVOKABLE void download();
    Q_INVOKABLE void cancel();

Q_SIGNALS:
    void availableChanged();
    void downloadChanged();

private:
    // The steps of a download, each starting the next
    void findBuild(int daysAgo);
    void readStart();
    void readDirectory(quint64 offset, quint64 length);
    void nextDirectory();
    void readTiles();
    //! Fetches these bytes of the build, and nothing else: a server that would send the whole
    //! file, over 100 GB, is cut off
    void fetch(quint64 offset, quint64 length, std::function<void(const QByteArray &)> done);
    void finish(const QString &error);

    QNetworkAccessManager *m_network = nullptr;
    QUrl m_build;
    VectorMap::Header m_header;
    QList<VectorMap::Entry> m_entries;
    QList<VectorMap::Entry> m_directories; // still to be read
    bool m_busy = false;
    quint64 m_total = 1; // bytes of tiles, for the progress
    QPointer<QNetworkReply> m_reply;
    std::unique_ptr<QSaveFile> m_file;
    qreal m_progress = 0;
    QString m_error;
};

//! image://localmap/z/x/y
class LocalMapImageProvider : public QQuickImageProvider
{
public:
    LocalMapImageProvider();
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
};
