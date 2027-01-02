/*
 * SPDX-FileCopyrightText: 2027 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QImage>
#include <QQuickItem>
#include <QTimer>

#include "maptiles.h"

/*!
 * A map of OpenStreetMap, with the installed world map wherever that is missing.
 *
 * Moving it only moves pictures the graphics card already has. Tiles are fetched, decoded and drawn
 * in the background. Until they arrive, those of a nearby zoom level stand in for them.
 *
 * Places on the map are in world units: the whole world is a square from 0,0 (north west) to 1,1.
 */
class TileMap : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(double zoomLevel READ zoomLevel WRITE setZoomLevel NOTIFY cameraChanged)
    Q_PROPERTY(double minimumZoomLevel READ minimumZoomLevel NOTIFY minimumZoomLevelChanged)
    Q_PROPERTY(double maximumZoomLevel READ maximumZoomLevel CONSTANT)
    /// The middle of the view, in world units
    Q_PROPERTY(double centerX READ centerX NOTIFY cameraChanged)
    Q_PROPERTY(double centerY READ centerY NOTIFY cameraChanged)
    /// Width of the whole world in pixels
    Q_PROPERTY(double worldSize READ worldSize NOTIFY cameraChanged)

public:
    explicit TileMap(QQuickItem *parent = nullptr);
    ~TileMap() override;

    double zoomLevel() const;
    void setZoomLevel(double zoomLevel);
    double minimumZoomLevel() const;
    double maximumZoomLevel() const;
    double centerX() const;
    double centerY() const;
    double worldSize() const;

    Q_INVOKABLE void centerOn(double latitude, double longitude);
    /// Moves the view by this many pixels
    Q_INVOKABLE void pan(double dx, double dy);
    /// Zooms while the spot at x, y in the view stays where it is
    Q_INVOKABLE void zoomAround(double zoomLevel, double x, double y);

    Q_INVOKABLE static QPointF toWorld(double latitude, double longitude);
    Q_INVOKABLE double centerLatitude() const;
    Q_INVOKABLE double centerLongitude() const;

Q_SIGNALS:
    /// Once for every move, when zoom and centre are both up to date
    void cameraChanged();
    void minimumZoomLevelChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *data) override;
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData &value) override;

private:
    enum class State {
        Loading,
        Arrived, ///< the image waits to be handed to the graphics card
        Shown,
        Failed,
    };
    struct Loaded {
        State state = State::Loading;
        QImage image;
        QList<MapLabel> labels; ///< the names that belong to this tile
        qint64 failedAt = 0;
    };

    void setCamera(double zoomLevel, double x, double y);
    int tileZoom() const;
    /// Tiles of one zoom level in view. Columns may lie past either edge, as the world repeats.
    QRect tilesInView(int z) const;
    MapTile wrapped(bool local, int z, int column, int row) const;
    /// The names of the tiles that show, placed where they do not cover each other
    void updateLabels(QSGNode *parent, double left, double top, double ratio);
    void scheduleRequests();
    void updateRequests();
    void tileFinished(const MapTile &tile, const QImage &image, const QList<MapLabel> &labels, bool offline);
    bool has(const MapTile &tile) const;

    double m_zoom = 2;
    double m_x = 0.5;
    double m_y = 0.5;
    bool m_offline = false;
    int m_ratio = 100; ///< device pixel ratio in percent
    int m_scheduledZoom = -1;
    QHash<MapTile, Loaded> m_tiles;
    QTimer m_requestTimer;
    QTimer m_retryTimer;
    QElapsedTimer m_clock;
};
