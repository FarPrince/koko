/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "localmap.h"
#include "vectormap.h"

using namespace Qt::StringLiterals;

LocalMapImageProvider::LocalMapImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image, QQmlImageProviderBase::ForceAsynchronousImageLoading)
{
}

QImage LocalMapImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    static VectorMap map(QStringLiteral(KOKO_WORLD_MAP));

    const QStringList parts = id.split(u'/');
    if (parts.size() != 3) {
        return {};
    }
    const int side = requestedSize.width() > 0 ? qMin(requestedSize.width(), 1024) : 512;
    const QImage image = map.render(parts.at(0).toInt(), parts.at(1).toInt(), parts.at(2).toInt(), side);
    if (size) {
        *size = image.size();
    }
    return image;
}
