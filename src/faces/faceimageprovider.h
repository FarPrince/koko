/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QQuickImageProvider>

/*!
 * Provides cropped face thumbnails (square, with margin).
 * Register with: engine.addImageProvider(QStringLiteral("faces"), new FaceImageProvider);
 * Ids: "face/<faceId>" and "person/<personId>" (largest face of that person).
 * A trailing "?anything" query is ignored (used for cache busting).
 */
class FaceImageProvider : public QQuickImageProvider
{
public:
    FaceImageProvider();
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
};
