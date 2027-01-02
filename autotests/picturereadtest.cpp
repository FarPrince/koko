/*
 * SPDX-FileCopyrightText: 2027 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include <QPainter>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <exiv2/exiv2.hpp>

#include <memory>

#include "pictureprovider.h"
#include "videolength.h"

class PictureReadTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;

    QString picture(const QString &name, int orientation)
    {
        QImage image(800, 600, QImage::Format_RGB32);
        image.fill(Qt::blue);
        QPainter(&image).fillRect(0, 0, 400, 300, Qt::red); // top left as stored
        const QString path = m_dir.filePath(name);
        image.save(path);
        if (orientation > 1) {
            auto file = Exiv2::ImageFactory::open(path.toStdString());
            file->readMetadata();
            file->exifData()["Exif.Image.Orientation"] = uint16_t(orientation);
            file->writeMetadata();
        }
        return path;
    }

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
    }

    void sizes()
    {
        QCOMPARE(PictureProvider::read(picture(QStringLiteral("a.jpg"), 1), 200).size(), QSize(200, 150));
        // Never enlarged
        QCOMPARE(PictureProvider::read(picture(QStringLiteral("b.jpg"), 1), 2000).size(), QSize(800, 600));
        // The width is that of the picture once turned
        const QImage turned = PictureProvider::read(picture(QStringLiteral("c.jpg"), 6), 300);
        QCOMPARE(turned.size(), QSize(300, 400));
        QVERIFY(qRed(turned.pixel(280, 20)) > 200);
        QVERIFY(PictureProvider::read(m_dir.filePath(QStringLiteral("none.jpg")), 200).isNull());
    }

    void provider()
    {
        // A name a URL would not survive
        const QString path = picture(QStringLiteral("50% #1 ü?.jpg"), 1);
        PictureProvider provider;
        const auto id = [](const QString &file) {
            return QString::fromLatin1(file.toUtf8().toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
        };
        std::unique_ptr<QQuickImageResponse> response(provider.requestImageResponse(id(path), QSize(200, 0)));
        QSignalSpy finished(response.get(), &QQuickImageResponse::finished);
        QVERIFY(finished.wait());
        QVERIFY(response->errorString().isEmpty());

        std::unique_ptr<QQuickImageResponse> missing(provider.requestImageResponse(id(QStringLiteral("/none")), QSize(200, 0)));
        QSignalSpy failed(missing.get(), &QQuickImageResponse::finished);
        QVERIFY(failed.wait());
        QVERIFY(!missing->errorString().isEmpty());

        // Gone before it is done
        delete provider.requestImageResponse(id(path), QSize(300, 0));
    }

    void videoLength()
    {
        const auto box = [](const char *name, const QByteArray &contents) {
            QByteArray size(4, 0);
            qToBigEndian<quint32>(8 + contents.size(), size.data());
            return size + name + contents;
        };
        QByteArray header(100, 0);
        qToBigEndian<quint32>(600, header.data() + 12);
        qToBigEndian<quint32>(600 * 75, header.data() + 16);

        const auto write = [this](const QString &name, const QByteArray &data) {
            QFile file(m_dir.filePath(name));
            (void)file.open(QIODevice::WriteOnly);
            file.write(data);
            return file.fileName();
        };
        const QByteArray video = box("ftyp", "isom") + box("mdat", QByteArray(5000, 'x')) + box("moov", box("mvhd", header));
        QCOMPARE(VideoLength::read(write(QStringLiteral("a.mp4"), video)), 75000);
        QCOMPARE(VideoLength::read(write(QStringLiteral("cut.mp4"), video.left(5050))), 0);
        QCOMPARE(VideoLength::read(write(QStringLiteral("b.mkv"), "\x1a\x45\xdf\xa3 something else entirely")), 0);
    }
};

QTEST_MAIN(PictureReadTest)

#include "picturereadtest.moc"
