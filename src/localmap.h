/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QQuickImageProvider>

//! image://localmap/z/x/y: tiles of the world map that is installed with the app
class LocalMapImageProvider : public QQuickImageProvider
{
public:
    LocalMapImageProvider();
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
};
