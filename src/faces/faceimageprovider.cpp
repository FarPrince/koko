/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "faceimageprovider.h"

#include "facestorage.h"

#include <QImageReader>
#include <QPainter>

FaceImageProvider::FaceImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QImage FaceImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    QString key = id.section(QLatin1Char('?'), 0, 0);
    const QString kind = key.section(QLatin1Char('/'), 0, 0);
    const int number = key.section(QLatin1Char('/'), 1, 1).toInt();

    FaceStorage *storage = FaceStorage::instance();
    int faceId = 0;
    if (kind == QLatin1String("face")) {
        faceId = number;
    } else if (kind == QLatin1String("person")) {
        faceId = storage->representativeFace(number);
    }

    const int side = (requestedSize.isValid() && requestedSize.width() > 0) ? qMax(requestedSize.width(), requestedSize.height()) : 256;
    QImage result(side, side, QImage::Format_ARGB32_Premultiplied);
    result.fill(Qt::transparent);
    if (size) {
        *size = QSize(side, side);
    }

    const FaceRecord face = storage->face(faceId);
    if (face.id == 0) {
        return result;
    }

    QImageReader reader(face.imagePath);
    reader.setAutoTransformEnabled(true);
    const QImage source = reader.read();
    if (source.isNull()) {
        return result;
    }

    // Square crop around the face with 40% margin, centred.
    const double cx = (face.box.x() + face.box.width() / 2) * source.width();
    const double cy = (face.box.y() + face.box.height() / 2) * source.height();
    double half = qMax(face.box.width() * source.width(), face.box.height() * source.height()) * 0.7;
    half = qMax(half, 8.0);
    QRectF crop(cx - half, cy - half, half * 2, half * 2);
    crop = crop.intersected(QRectF(source.rect()));
    // keep square after clipping
    const double s = qMin(crop.width(), crop.height());
    crop = QRectF(crop.center().x() - s / 2, crop.center().y() - s / 2, s, s).intersected(QRectF(source.rect()));

    const QImage cropped = source.copy(crop.toAlignedRect());
    QPainter p(&result);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(QRect(0, 0, side, side), cropped);
    return result;
}
