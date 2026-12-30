/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QHash>
#include <QMutex>
#include <QObject>
#include <QRectF>
#include <QSqlDatabase>
#include <QString>
#include <QVector>

#include "facedetector.h"

struct PersonInfo {
    int id = 0;
    QString name;
    int photoCount = 0;
};

struct FaceRecord {
    int id = 0;
    QString imagePath;
    QRectF box;
    int personId = 0; //!< 0 when unassigned
};

/*!
 * SQLite persistence and incremental clustering of faces.
 * Uses its own database file (<GenericData>/koko/faces.sqlite3). Thread safe: every thread
 * gets its own connection and clustering state is protected by a mutex.
 *
 * Tables: people(id, name), faces(id, imageUrl, bx, by, bw, bh, embedding BLOB, personId),
 *         scanned(imageUrl, scannedAt)
 */
class FaceStorage : public QObject
{
    Q_OBJECT
public:
    static FaceStorage *instance();

    /*! Cosine similarity above which a face joins an existing person. */
    static constexpr double ClusterThreshold = 0.363; // SFace's recommended cosine threshold

    /*! Normalises a url ("file:///a/b.jpg" or "/a/b.jpg") to the key stored in the db. */
    static QString keyForUrl(const QUrl &url);

    bool isScanned(const QString &imagePath);
    /*! Atomically stores the faces of an image (possibly none), assigns people, and marks it as scanned. */
    void storeImageFaces(const QString &imagePath, const QVector<DetectedFace> &faces);
    void forgetImage(const QString &imagePath);
    /*! Forget all scan results (keeps people names only through re-clustering being lost). */
    void clearAll();

    QList<PersonInfo> people(int minimumPhotos = 1);
    PersonInfo person(int personId);
    QStringList imagesForPerson(int personId);
    QList<FaceRecord> facesForImage(const QString &imagePath);
    FaceRecord face(int faceId);
    /*! Id of the largest face of the person, used for the avatar. 0 if none. */
    int representativeFace(int personId);

    Q_INVOKABLE bool renamePerson(int personId, const QString &name);
    /*! Moves all faces of source into target and deletes source. */
    Q_INVOKABLE bool mergePeople(int sourceId, int targetId);
    /*! Detaches a face from its person and puts it into a new, unnamed person. */
    Q_INVOKABLE int splitFace(int faceId);

Q_SIGNALS:
    void peopleChanged();
    void facesChanged(const QString &imagePath);

private:
    explicit FaceStorage(QObject *parent = nullptr);
    QSqlDatabase db();
    void createSchema(QSqlDatabase &database);
    void loadCentroids();
    int assign(const QVector<float> &embedding, bool &created);
    static QByteArray pack(const QVector<float> &v);
    static QVector<float> unpack(const QByteArray &b);

    struct Centroid {
        QVector<double> sum;
        int count = 0;
    };

    QMutex m_mutex; // clustering state + writes
    QHash<int, Centroid> m_centroids;
    bool m_centroidsLoaded = false;
    QString m_path;
};
