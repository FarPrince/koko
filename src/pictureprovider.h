/*
 * SPDX-FileCopyrightText: 2027 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QCache>
#include <QImage>
#include <QMutex>
#include <QQuickAsyncImageProvider>
#include <QThreadPool>

/*!
 * Pictures at the size of their tile in a grid: image://picture/ and then the path in URL safe
 * base64, as PictureGrouper gives it. Any file name survives in that form, where a URL would change
 * some. Only the width of the source size counts.
 *
 * Qt Quick decodes the files of all Image items one after another. This uses several threads, takes
 * the newest request first, as that is what is in view while scrolling, and drops those whose tile
 * is gone.
 */
class PictureProvider : public QQuickAsyncImageProvider
{
public:
    PictureProvider();
    ~PictureProvider() override;

    /// The picture, turned upright and no wider than this. Null if it cannot be read.
    static QImage read(const QString &path, int width);

    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &requestedSize) override;

private:
    friend class PictureResponse;

    struct Key {
        QString path;
        int width = 0;
        qint64 modified = 0;
        bool operator==(const Key &) const = default;
        friend size_t qHash(const Key &key, size_t seed = 0)
        {
            return qHashMulti(seed, key.path, key.width, key.modified);
        }
    };

    QImage load(const QString &path, int width);

    QMutex m_mutex;
    QCache<Key, QImage> m_cache; // cost in KiB
    QThreadPool m_pool;
    int m_requests = 0;
};
