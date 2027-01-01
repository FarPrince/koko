/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "localmap.h"
#include "vectormap.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QMutex>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QStandardPaths>
#include <QUrl>

#include <KLocalizedString>

using namespace Qt::StringLiterals;

// Protomaps publishes a build of the whole world (OpenStreetMap data, ODbL) every day and keeps
// about a week of them. Only the low zooms at its start are fetched, once, when asked for.
static QString builds()
{
    return qEnvironmentVariable("GALLERY_MAP_BUILDS", u"https://build.protomaps.com/"_s);
}
static constexpr int s_maxZoom = 6; // countries and regions
static constexpr quint64 s_largest = 400 * 1024 * 1024;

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
    return m_busy;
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
    if (m_busy) {
        return;
    }
    m_busy = true;
    m_error.clear();
    m_progress = 0;
    m_entries.clear();
    m_directories.clear();
    if (!m_network) {
        m_network = new QNetworkAccessManager(this);
        m_network->setRedirectPolicy(QNetworkRequest::NoLessSafeRedirectPolicy);
    }
    Q_EMIT downloadChanged();
    findBuild(0);
}

void LocalMap::findBuild(int daysAgo)
{
    if (daysAgo > 10) {
        finish(i18nc("@info", "Could not find a map to download. The built-in world map is still shown."));
        return;
    }
    const QString day = QDateTime::currentDateTimeUtc().addDays(-daysAgo).toString(u"yyyyMMdd"_s);
    m_build = QUrl(builds() + day + u".pmtiles"_s);
    m_reply = m_network->head(QNetworkRequest(m_build));
    connect(m_reply, &QNetworkReply::finished, this, [this, daysAgo] {
        QNetworkReply *reply = m_reply;
        m_reply = nullptr;
        reply->deleteLater();
        const auto status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() == QNetworkReply::OperationCanceledError) {
            finish({});
        } else if (status == 200) {
            readStart();
        } else if (status == 0) {
            finish(i18nc("@info", "Could not download the map: %1", reply->errorString()));
        } else {
            findBuild(daysAgo + 1);
        }
    });
}

void LocalMap::fetch(quint64 offset, quint64 length, std::function<void(const QByteArray &)> done)
{
    if (length == 0 || length > s_largest) {
        finish(i18nc("@info", "The map on the server is not in the expected form."));
        return;
    }
    QNetworkRequest request(m_build);
    request.setRawHeader("Range", "bytes=" + QByteArray::number(offset) + '-' + QByteArray::number(offset + length - 1));
    m_reply = m_network->get(request);
    connect(m_reply, &QNetworkReply::metaDataChanged, this, [this] {
        const int status = m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 200) {
            m_reply->abort();
        }
    });
    connect(m_reply, &QNetworkReply::downloadProgress, this, [this](qint64 received) {
        // The tiles are nearly all of it; they go straight to the file
        if (m_file) {
            m_file->write(m_reply->readAll());
            m_progress = qreal(received) / m_total;
            Q_EMIT downloadChanged();
        }
    });
    connect(m_reply, &QNetworkReply::finished, this, [this, length, done] {
        QNetworkReply *reply = m_reply;
        m_reply = nullptr;
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 200) {
            finish(i18nc("@info", "The server does not allow downloading part of the map."));
        } else if (reply->error() == QNetworkReply::OperationCanceledError) {
            finish({});
        } else if (reply->error() != QNetworkReply::NoError) {
            finish(i18nc("@info", "Could not download the map: %1", reply->errorString()));
        } else {
            const QByteArray data = reply->readAll();
            if (!m_file && quint64(data.size()) != length) {
                finish(i18nc("@info", "The map on the server is not in the expected form."));
            } else {
                done(data);
            }
        }
    });
}

void LocalMap::readStart()
{
    fetch(0, 127, [this](const QByteArray &bytes) {
        if (!VectorMap::readHeader(bytes, m_header)) {
            finish(i18nc("@info", "The map on the server is not in the expected form."));
            return;
        }
        readDirectory(m_header.rootOffset, m_header.rootLength);
    });
}

void LocalMap::readDirectory(quint64 offset, quint64 length)
{
    fetch(offset, length, [this](const QByteArray &bytes) {
        const quint64 limit = VectorMap::tilesUpTo(qMin(s_maxZoom, m_header.maxZoom));
        const auto entries = VectorMap::directory(bytes, m_header.gzipDirectories);
        for (VectorMap::Entry entry : entries) {
            if (entry.id >= limit) {
                continue;
            }
            if (entry.run == 0) {
                m_directories << entry;
            } else {
                entry.run = quint32(qMin<quint64>(entry.run, limit - entry.id));
                m_entries << entry;
            }
        }
        nextDirectory();
    });
}

void LocalMap::nextDirectory()
{
    // A few directories cover these zooms; a great many would mean something is wrong
    if (m_entries.size() > 20000 || m_directories.size() > 64) {
        finish(i18nc("@info", "The map on the server is not in the expected form."));
    } else if (m_directories.isEmpty()) {
        readTiles();
    } else {
        const VectorMap::Entry next = m_directories.takeFirst();
        readDirectory(m_header.leafOffset + next.offset, next.length);
    }
}

void LocalMap::readTiles()
{
    std::sort(m_entries.begin(), m_entries.end(), [](const VectorMap::Entry &a, const VectorMap::Entry &b) {
        return a.id < b.id;
    });
    // The archive is ordered by tile, so these tiles' bytes are all at the start of its data
    quint64 end = 0;
    for (const VectorMap::Entry &entry : std::as_const(m_entries)) {
        end = qMax(end, entry.offset + entry.length);
    }

    QDir().mkpath(QFileInfo(path()).path());
    // Written beside the real name and moved there only once it is complete
    m_file = std::make_unique<QSaveFile>(path());
    if (!m_file->open(QIODevice::WriteOnly)) {
        finish(m_file->errorString());
        return;
    }
    m_file->write(VectorMap::archiveStart(m_header, m_entries, qMin(s_maxZoom, m_header.maxZoom), end));
    m_total = end;
    fetch(m_header.dataOffset, end, [this, end](const QByteArray &rest) {
        m_file->write(rest);
        const qint64 tiles = m_file->pos();
        if (quint64(tiles) < end || !m_file->commit()) {
            finish(i18nc("@info", "Could not save the map: %1", m_file->errorString()));
        } else {
            finish({});
        }
    });
}

void LocalMap::finish(const QString &error)
{
    m_file.reset(); // an uncommitted file is thrown away
    m_busy = false;
    m_error = error;
    Q_EMIT downloadChanged();
    Q_EMIT availableChanged();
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
