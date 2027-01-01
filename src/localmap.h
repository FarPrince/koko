/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QObject>
#include <QPointer>
#include <QQuickImageProvider>
#include <QSaveFile>
#include <QtQml/qqmlregistration.h>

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
    QNetworkAccessManager *m_network = nullptr;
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
