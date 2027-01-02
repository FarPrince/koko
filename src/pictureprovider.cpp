/*
 * SPDX-FileCopyrightText: 2027 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "pictureprovider.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QTransform>

#include <exiv2/exiv2.hpp>

#include <atomic>
#include <memory>

using namespace Qt::StringLiterals;

namespace
{
// Pictures that take longer than this to read, such as HEIC, are kept on disk once read
constexpr qint64 s_slowMs = 100;
constexpr qint64 s_diskCacheBytes = 400 * 1024 * 1024;

QString cacheDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + u"/pictures"_s;
}

QString cacheFile(const QString &path, qint64 modified, int width)
{
    const QByteArray key = path.toUtf8() + '\n' + QByteArray::number(modified);
    return cacheDirectory() + u'/' + QString::fromLatin1(QCryptographicHash::hash(key, QCryptographicHash::Md5).toHex()) + u'-' + QString::number(width) + u".jpg"_s;
}

// Removes the oldest files once there are too many, down to three quarters
void pruneCache()
{
    const QFileInfoList files = QDir(cacheDirectory()).entryInfoList(QDir::Files, QDir::Time | QDir::Reversed);
    qint64 total = 0;
    for (const QFileInfo &file : files) {
        total += file.size();
    }
    if (total <= s_diskCacheBytes) {
        return;
    }
    for (const QFileInfo &file : files) {
        if (total <= s_diskCacheBytes * 3 / 4) {
            break;
        }
        total -= file.size();
        QFile::remove(file.filePath());
    }
}

bool isRaw(const QString &path)
{
    static const QSet<QString> suffixes{u"3fr"_s, u"arw"_s, u"cr2"_s, u"cr3"_s, u"dng"_s, u"erf"_s, u"kdc"_s, u"mrw"_s, u"nef"_s, u"nrw"_s,
                                        u"orf"_s, u"pef"_s, u"raf"_s, u"raw"_s, u"rw2"_s, u"rwl"_s, u"sr2"_s, u"srf"_s, u"srw"_s, u"x3f"_s};
    return suffixes.contains(QFileInfo(path).suffix().toLower());
}

// Camera raw files carry a finished JPEG, which is read many times faster than the raw picture
QImage readPreview(const QString &path, int width)
{
    try {
        const QByteArray name = QFile::encodeName(path);
        const auto file = Exiv2::ImageFactory::open(std::string(name.constData(), name.size()));
        file->readMetadata();

        Exiv2::PreviewManager manager(*file);
        const Exiv2::PreviewPropertiesList previews = manager.getPreviewProperties(); // smallest first
        const Exiv2::PreviewProperties *chosen = nullptr;
        for (const Exiv2::PreviewProperties &preview : previews) {
            if (preview.mimeType_ == "image/jpeg") {
                chosen = &preview;
                if (int(std::min(preview.width_, preview.height_)) >= width) {
                    break;
                }
            }
        }
        if (!chosen || int(std::max(chosen->width_, chosen->height_)) < width) {
            return {};
        }
        const Exiv2::PreviewImage preview = manager.getPreviewImage(*chosen);
        const QByteArray data = QByteArray::fromRawData(reinterpret_cast<const char *>(preview.pData()), preview.size());

        // The preview lies as the sensor did; how to turn it is noted in the file around it
        int orientation = 1;
        const auto noted = file->exifData().findKey(Exiv2::ExifKey("Exif.Image.Orientation"));
        if (noted != file->exifData().end() && noted->count() > 0) {
            orientation = int(noted->toInt64());
        }
        const bool sideways = orientation >= 5 && orientation <= 8;

        QBuffer buffer;
        buffer.setData(data);
        buffer.open(QIODevice::ReadOnly);
        QImageReader reader(&buffer, "jpeg");
        const QSize stored = reader.size();
        const int storedWidth = sideways ? stored.height() : stored.width();
        if (storedWidth > width) {
            reader.setScaledSize((QSizeF(stored) * width / storedWidth).toSize().expandedTo(QSize(1, 1)));
        }
        QImage image = reader.read();
        QTransform turn;
        switch (orientation) {
        case 3:
            turn.rotate(180);
            break;
        case 6:
            turn.rotate(90);
            break;
        case 8:
            turn.rotate(270);
            break;
        default: // the mirrored ones do not come from cameras
            return image;
        }
        return image.transformed(turn);
    } catch (...) {
        return {};
    }
}
}

class PictureResponse : public QQuickImageResponse
{
public:
    /// What the job and the response share, as either can be gone before the other
    struct Shared {
        QMutex mutex;
        std::atomic<bool> cancelled = false;
        PictureResponse *response = nullptr;
    };

    PictureResponse()
        : m_shared(std::make_shared<Shared>())
    {
        m_shared->response = this;
    }

    ~PictureResponse() override
    {
        QMutexLocker lock(&m_shared->mutex);
        m_shared->response = nullptr;
    }

    std::shared_ptr<Shared> shared() const
    {
        return m_shared;
    }

    QQuickTextureFactory *textureFactory() const override
    {
        return QQuickTextureFactory::textureFactoryForImage(m_image);
    }

    QString errorString() const override
    {
        return m_image.isNull() ? u"Cannot read the picture"_s : QString();
    }

    void cancel() override
    {
        m_shared->cancelled = true;
    }

    static void finish(const std::shared_ptr<Shared> &shared, const QImage &image)
    {
        QMutexLocker lock(&shared->mutex);
        if (shared->response) {
            shared->response->m_image = image;
            // Queued, as the receiver may delete the response at once
            QMetaObject::invokeMethod(shared->response, &QQuickImageResponse::finished, Qt::QueuedConnection);
        }
    }

private:
    std::shared_ptr<Shared> m_shared;
    QImage m_image;
};

PictureProvider::PictureProvider()
    : m_cache(192 * 1024)
{
    // One less than there are, so that the interface always has one
    m_pool.setMaxThreadCount(qBound(2, QThread::idealThreadCount() - 1, 8));
    m_pool.setThreadPriority(QThread::LowPriority);
    QDir().mkpath(cacheDirectory());
    m_pool.start(pruneCache, -1);
}

PictureProvider::~PictureProvider()
{
    m_pool.clear();
    m_pool.waitForDone();
}

QQuickImageResponse *PictureProvider::requestImageResponse(const QString &id, const QSize &requestedSize)
{
    const QString path = QString::fromUtf8(QByteArray::fromBase64(id.toLatin1(), QByteArray::Base64UrlEncoding));
    const int width = requestedSize.width() > 0 ? requestedSize.width() : 512;
    auto response = new PictureResponse;
    // In the order asked for: the grid asks for what is in view before what is just outside it
    m_pool.start([this, path, width, shared = response->shared()] {
        PictureResponse::finish(shared, shared->cancelled ? QImage() : load(path, width));
    });
    return response;
}

QImage PictureProvider::load(const QString &path, int width)
{
    const Key key{path, width, QFileInfo(path).lastModified().toMSecsSinceEpoch()};
    {
        QMutexLocker lock(&m_mutex);
        if (const QImage *cached = m_cache.object(key)) {
            return *cached;
        }
    }

    const QString suffix = QFileInfo(path).suffix().toLower();
    const bool quick = suffix == "jpg"_L1 || suffix == "jpeg"_L1 || width > 1024;
    QImage image;
    if (quick) {
        image = read(path, width);
    } else {
        // Kept at one of two widths, whatever the size of the tiles
        const int keptWidth = width <= 512 ? 512 : 1024;
        const QString kept = cacheFile(path, key.modified, keptWidth);
        if (QFileInfo::exists(kept)) {
            image = read(kept, width);
        }
        if (image.isNull()) {
            QElapsedTimer timer;
            timer.start();
            image = read(path, keptWidth);
            if (timer.elapsed() > s_slowMs && !image.isNull() && !image.hasAlphaChannel()) {
                QSaveFile file(kept);
                if (file.open(QIODevice::WriteOnly) && image.save(&file, "jpeg", 88)) {
                    file.commit();
                }
            }
            if (image.width() > width) {
                image = image.scaledToWidth(width, Qt::SmoothTransformation);
            }
        }
    }

    if (!image.isNull()) {
        QMutexLocker lock(&m_mutex);
        m_cache.insert(key, new QImage(image), qMax<qsizetype>(1, image.sizeInBytes() / 1024));
    }
    return image;
}

QImage PictureProvider::read(const QString &path, int width)
{
    QImage image = isRaw(path) ? readPreview(path, width) : QImage();
    if (image.isNull()) {
        QImageReader reader(path);
        reader.setAutoTransform(true);

        // Reading at the smaller size is several times faster for JPEG files
        const QSize stored = reader.size();
        const bool sideways = reader.transformation() & QImageIOHandler::TransformationRotate90;
        const int storedWidth = sideways ? stored.height() : stored.width();
        if (storedWidth > width) {
            reader.setScaledSize((QSizeF(stored) * width / storedWidth).toSize().expandedTo(QSize(1, 1)));
        }
        image = reader.read();
    }
    if (image.width() > width) { // a format that does not know its size before it is read
        image = image.scaledToWidth(width, Qt::SmoothTransformation);
    }
    if (!image.isNull()) {
        // What the graphics card is given, so that nothing is left to convert while drawing
        image.convertTo(image.hasAlphaChannel() ? QImage::Format_ARGB32_Premultiplied : QImage::Format_RGB32);
    }
    return image;
}
