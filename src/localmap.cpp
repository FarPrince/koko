/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "localmap.h"
#include "vectormap.h"

#include <QDir>
#include <QMutex>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QStandardPaths>
#include <QUrl>

#include <KLocalizedString>

using namespace Qt::StringLiterals;

// An extract of the Protomaps basemap (OpenStreetMap data, ODbL), kept with the project so that
// Protomaps' own servers are not used by every copy of the app
static const QString s_url = u"https://github.com/FarPrince/koko/releases/download/map-data/world.pmtiles"_s;

LocalMap::LocalMap(QObject *parent)
    : QObject(parent)
{
}

LocalMap::~LocalMap() = default;

QString LocalMap::path()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/koko/world.pmtiles"_s;
}

bool LocalMap::available() const
{
    return QFile::exists(path());
}

bool LocalMap::downloading() const
{
    return !m_reply.isNull();
}

qreal LocalMap::progress() const
{
    return m_progress;
}

QString LocalMap::error() const
{
    return m_error;
}

void LocalMap::download()
{
    if (m_reply) {
        return;
    }
    m_error.clear();
    m_progress = 0;
    QDir().mkpath(QFileInfo(path()).path());
    // Written beside the real name and moved there only once it is complete
    m_file = std::make_unique<QSaveFile>(path());
    if (!m_file->open(QIODevice::WriteOnly)) {
        m_error = m_file->errorString();
        Q_EMIT downloadChanged();
        return;
    }
    if (!m_network) {
        m_network = new QNetworkAccessManager(this);
        m_network->setRedirectPolicy(QNetworkRequest::NoLessSafeRedirectPolicy);
    }
    m_reply = m_network->get(QNetworkRequest(QUrl(s_url)));
    connect(m_reply, &QNetworkReply::readyRead, this, [this] {
        m_file->write(m_reply->readAll());
    });
    connect(m_reply, &QNetworkReply::downloadProgress, this, [this](qint64 received, qint64 total) {
        if (total > 0) {
            m_progress = qreal(received) / total;
            Q_EMIT downloadChanged();
        }
    });
    connect(m_reply, &QNetworkReply::finished, this, [this] {
        QNetworkReply *reply = m_reply;
        m_reply = nullptr;
        reply->deleteLater();
        if (reply->error() == QNetworkReply::NoError) {
            m_file->write(reply->readAll());
            if (!m_file->commit()) {
                m_error = m_file->errorString();
            }
        } else if (reply->error() != QNetworkReply::OperationCanceledError) {
            m_error = i18nc("@info", "Could not download the map: %1", reply->errorString());
        }
        m_file.reset(); // an uncommitted file is thrown away
        Q_EMIT downloadChanged();
        Q_EMIT availableChanged();
    });
    Q_EMIT downloadChanged();
}

void LocalMap::cancel()
{
    if (m_reply) {
        m_reply->abort();
    }
}

LocalMapImageProvider::LocalMapImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image, QQmlImageProviderBase::ForceAsynchronousImageLoading)
{
}

QImage LocalMapImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    static QMutex mutex;
    static std::unique_ptr<VectorMap> map;
    {
        QMutexLocker lock(&mutex);
        if (!map || !map->isValid()) {
            map = std::make_unique<VectorMap>(LocalMap::path());
        }
    }

    const QStringList parts = id.split(u'/');
    if (parts.size() != 3) {
        return {};
    }
    const int side = requestedSize.width() > 0 ? qMin(requestedSize.width(), 1024) : 512;
    const QImage image = map->render(parts.at(0).toInt(), parts.at(1).toInt(), parts.at(2).toInt(), side);
    if (size) {
        *size = image.size();
    }
    return image;
}

#include "moc_localmap.cpp"
