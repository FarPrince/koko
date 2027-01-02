/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "facestorage.h"
#include "library.h"

#include <algorithm>

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QMutexLocker>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QThread>
#include <QUrl>

#include <cmath>

FaceStorage *FaceStorage::instance()
{
    static FaceStorage *s = new FaceStorage(); // lives for the process lifetime
    return s;
}

FaceStorage::FaceStorage(QObject *parent)
    : QObject(parent)
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/koko");
    QDir().mkpath(dir);
    m_path = dir + QStringLiteral("/faces.sqlite3");
    QSqlDatabase d = db();
    createSchema(d);
}

QString FaceStorage::keyForUrl(const QUrl &url)
{
    return url.isLocalFile() ? url.toLocalFile() : url.toString();
}

QSqlDatabase FaceStorage::db()
{
    const QString name = QStringLiteral("koko-faces-%1").arg(reinterpret_cast<quintptr>(QThread::currentThread()), 0, 16);
    if (QSqlDatabase::contains(name)) {
        return QSqlDatabase::database(name);
    }
    QSqlDatabase d = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), name);
    d.setDatabaseName(m_path);
    if (!d.open()) {
        qWarning() << "FaceStorage: cannot open database" << d.lastError().text();
        return d;
    }
    QSqlQuery pragma(d);
    pragma.exec(QStringLiteral("PRAGMA busy_timeout = 2000"));
    pragma.exec(QStringLiteral("PRAGMA journal_mode = WAL"));
    pragma.exec(QStringLiteral("PRAGMA foreign_keys = ON"));
    return d;
}

void FaceStorage::createSchema(QSqlDatabase &d)
{
    QSqlQuery q(d);
    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS people (id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL DEFAULT '')"));
    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS faces ("
                          "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                          "imageUrl TEXT NOT NULL, "
                          "bx REAL NOT NULL, by REAL NOT NULL, bw REAL NOT NULL, bh REAL NOT NULL, "
                          "embedding BLOB NOT NULL, "
                          "personId INTEGER REFERENCES people(id) ON DELETE SET NULL)"));
    q.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS faces_image ON faces(imageUrl)"));
    q.exec(QStringLiteral("CREATE INDEX IF NOT EXISTS faces_person ON faces(personId)"));
    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS scanned (imageUrl TEXT PRIMARY KEY, scannedAt TEXT NOT NULL)"));
}

QByteArray FaceStorage::pack(const QVector<float> &v)
{
    return QByteArray(reinterpret_cast<const char *>(v.constData()), v.size() * int(sizeof(float)));
}

QVector<float> FaceStorage::unpack(const QByteArray &b)
{
    QVector<float> v(b.size() / int(sizeof(float)));
    memcpy(v.data(), b.constData(), size_t(v.size()) * sizeof(float));
    return v;
}

void FaceStorage::loadCentroids()
{
    // m_mutex held
    m_centroids.clear();
    QSqlQuery q(db());
    q.exec(QStringLiteral("SELECT personId, embedding FROM faces WHERE personId IS NOT NULL"));
    while (q.next()) {
        const int pid = q.value(0).toInt();
        const QVector<float> e = unpack(q.value(1).toByteArray());
        Centroid &c = m_centroids[pid];
        if (c.sum.isEmpty()) {
            c.sum.fill(0.0, e.size());
        }
        if (c.sum.size() != e.size()) {
            continue;
        }
        for (int i = 0; i < e.size(); ++i) {
            c.sum[i] += e[i];
        }
        c.count++;
    }
    m_centroidsLoaded = true;
}

int FaceStorage::assign(const QVector<float> &embedding, bool &created)
{
    // m_mutex held
    if (!m_centroidsLoaded) {
        loadCentroids();
    }
    int best = 0;
    double bestSim = -1;
    for (auto it = m_centroids.cbegin(); it != m_centroids.cend(); ++it) {
        const Centroid &c = it.value();
        if (c.sum.size() != embedding.size() || c.count == 0) {
            continue;
        }
        double dot = 0;
        double norm = 0;
        for (int i = 0; i < embedding.size(); ++i) {
            dot += c.sum[i] * embedding[i];
            norm += c.sum[i] * c.sum[i];
        }
        norm = std::sqrt(norm);
        if (norm <= 0) {
            continue;
        }
        const double sim = dot / norm; // embedding is already unit length
        if (sim > bestSim) {
            bestSim = sim;
            best = it.key();
        }
    }

    created = false;
    QSqlDatabase d = db();
    if (best == 0 || bestSim < ClusterThreshold) {
        QSqlQuery q(d);
        q.exec(QStringLiteral("INSERT INTO people(name) VALUES('')"));
        best = q.lastInsertId().toInt();
        created = true;
        Centroid &c = m_centroids[best];
        c.sum.fill(0.0, embedding.size());
    }
    Centroid &c = m_centroids[best];
    for (int i = 0; i < embedding.size(); ++i) {
        c.sum[i] += embedding[i];
    }
    c.count++;
    return best;
}

bool FaceStorage::isScanned(const QString &imagePath)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral("SELECT 1 FROM scanned WHERE imageUrl = ?"));
    q.addBindValue(imagePath);
    return q.exec() && q.next();
}

void FaceStorage::storeImageFaces(const QString &imagePath, const QVector<DetectedFace> &faces)
{
    {
        QMutexLocker lock(&m_mutex);
        QSqlDatabase d = db();
        d.transaction();
        QSqlQuery q(d);
        for (const DetectedFace &f : faces) {
            if (f.embedding.isEmpty()) {
                continue;
            }
            bool created = false;
            const int pid = assign(f.embedding, created);
            q.prepare(QStringLiteral("INSERT INTO faces(imageUrl, bx, by, bw, bh, embedding, personId) VALUES(?,?,?,?,?,?,?)"));
            q.addBindValue(imagePath);
            q.addBindValue(f.box.x());
            q.addBindValue(f.box.y());
            q.addBindValue(f.box.width());
            q.addBindValue(f.box.height());
            q.addBindValue(pack(f.embedding));
            q.addBindValue(pid);
            if (!q.exec()) {
                qWarning() << "FaceStorage: insert face failed" << q.lastError().text();
            }
        }
        q.prepare(QStringLiteral("INSERT OR REPLACE INTO scanned(imageUrl, scannedAt) VALUES(?, ?)"));
        q.addBindValue(imagePath);
        q.addBindValue(QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
        q.exec();
        d.commit();
    }
    if (!faces.isEmpty()) {
        Q_EMIT peopleChanged();
        Q_EMIT facesChanged(imagePath);
    }
}

void FaceStorage::forgetImage(const QString &imagePath)
{
    {
        QMutexLocker lock(&m_mutex);
        QSqlDatabase d = db();
        QSqlQuery q(d);
        q.prepare(QStringLiteral("DELETE FROM faces WHERE imageUrl = ?"));
        q.addBindValue(imagePath);
        q.exec();
        q.prepare(QStringLiteral("DELETE FROM scanned WHERE imageUrl = ?"));
        q.addBindValue(imagePath);
        q.exec();
        q.exec(QStringLiteral("DELETE FROM people WHERE id NOT IN (SELECT DISTINCT personId FROM faces WHERE personId IS NOT NULL) AND name = ''"));
        m_centroidsLoaded = false;
    }
    Q_EMIT peopleChanged();
    Q_EMIT facesChanged(imagePath);
}

void FaceStorage::clearAll()
{
    {
        QMutexLocker lock(&m_mutex);
        QSqlQuery q(db());
        q.exec(QStringLiteral("DELETE FROM faces"));
        q.exec(QStringLiteral("DELETE FROM scanned"));
        q.exec(QStringLiteral("DELETE FROM people"));
        m_centroids.clear();
        m_centroidsLoaded = true;
    }
    Q_EMIT peopleChanged();
}

QList<PersonInfo> FaceStorage::people(int minimumPhotos)
{
    QList<PersonInfo> list;
    QHash<int, int> counts;
    Library::Scope library;
    QSqlQuery q(db());
    if (q.exec(QStringLiteral("SELECT DISTINCT personId, imageUrl FROM faces WHERE personId IS NOT NULL"))) {
        while (q.next()) {
            if (library.contains(q.value(1).toString())) {
                counts[q.value(0).toInt()]++;
            }
        }
    }
    q.prepare(QStringLiteral("SELECT p.id, p.name FROM people p ORDER BY p.id"));
    if (q.exec()) {
        while (q.next()) {
            const int count = counts.value(q.value(0).toInt());
            if (count > 0 && count >= minimumPhotos) {
                list.append({q.value(0).toInt(), q.value(1).toString(), count});
            }
        }
    }
    // Named people first, then by number of photos
    std::stable_sort(list.begin(), list.end(), [](const PersonInfo &a, const PersonInfo &b) {
        if (a.name.isEmpty() != b.name.isEmpty()) {
            return b.name.isEmpty();
        }
        return a.photoCount > b.photoCount;
    });
    return list;
}

PersonInfo FaceStorage::person(int personId)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral("SELECT p.id, p.name, (SELECT COUNT(DISTINCT imageUrl) FROM faces WHERE personId = p.id) FROM people p WHERE p.id = ?"));
    q.addBindValue(personId);
    if (q.exec() && q.next()) {
        return {q.value(0).toInt(), q.value(1).toString(), q.value(2).toInt()};
    }
    return {};
}

QStringList FaceStorage::imagesForPerson(int personId)
{
    QStringList list;
    Library::Scope library;
    QSqlQuery q(db());
    q.prepare(QStringLiteral("SELECT DISTINCT imageUrl FROM faces WHERE personId = ? ORDER BY imageUrl"));
    q.addBindValue(personId);
    if (q.exec()) {
        while (q.next()) {
            if (library.contains(q.value(0).toString())) {
                list.append(q.value(0).toString());
            }
        }
    }
    return list;
}

QList<FaceRecord> FaceStorage::facesForImage(const QString &imagePath)
{
    QList<FaceRecord> list;
    QSqlQuery q(db());
    q.prepare(QStringLiteral("SELECT id, imageUrl, bx, by, bw, bh, COALESCE(personId, 0) FROM faces WHERE imageUrl = ? ORDER BY bx"));
    q.addBindValue(imagePath);
    if (q.exec()) {
        while (q.next()) {
            list.append({q.value(0).toInt(), q.value(1).toString(), QRectF(q.value(2).toDouble(), q.value(3).toDouble(), q.value(4).toDouble(), q.value(5).toDouble()), q.value(6).toInt()});
        }
    }
    return list;
}

FaceRecord FaceStorage::face(int faceId)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral("SELECT id, imageUrl, bx, by, bw, bh, COALESCE(personId, 0) FROM faces WHERE id = ?"));
    q.addBindValue(faceId);
    if (q.exec() && q.next()) {
        return {q.value(0).toInt(), q.value(1).toString(), QRectF(q.value(2).toDouble(), q.value(3).toDouble(), q.value(4).toDouble(), q.value(5).toDouble()), q.value(6).toInt()};
    }
    return {};
}

int FaceStorage::representativeFace(int personId)
{
    QSqlQuery q(db());
    q.prepare(QStringLiteral("SELECT id, imageUrl FROM faces WHERE personId = ? ORDER BY bw * bh DESC"));
    q.addBindValue(personId);
    if (q.exec()) {
        while (q.next()) {
            if (Library::contains(q.value(1).toString())) {
                return q.value(0).toInt();
            }
        }
    }
    return 0;
}

bool FaceStorage::renamePerson(int personId, const QString &name)
{
    bool ok;
    {
        QMutexLocker lock(&m_mutex);
        QSqlQuery q(db());
        q.prepare(QStringLiteral("UPDATE people SET name = ? WHERE id = ?"));
        q.addBindValue(name.trimmed());
        q.addBindValue(personId);
        ok = q.exec();
    }
    if (ok) {
        Q_EMIT peopleChanged();
    }
    return ok;
}

bool FaceStorage::mergePeople(int sourceId, int targetId)
{
    if (sourceId == targetId || sourceId <= 0 || targetId <= 0) {
        return false;
    }
    {
        QMutexLocker lock(&m_mutex);
        QSqlDatabase d = db();
        d.transaction();
        QSqlQuery q(d);
        // Keep the source's name if the target has none
        q.prepare(QStringLiteral("UPDATE people SET name = (SELECT name FROM people WHERE id = ?) WHERE id = ? AND name = ''"));
        q.addBindValue(sourceId);
        q.addBindValue(targetId);
        q.exec();
        q.prepare(QStringLiteral("UPDATE faces SET personId = ? WHERE personId = ?"));
        q.addBindValue(targetId);
        q.addBindValue(sourceId);
        bool ok = q.exec();
        q.prepare(QStringLiteral("DELETE FROM people WHERE id = ?"));
        q.addBindValue(sourceId);
        ok = q.exec() && ok;
        if (!ok) {
            d.rollback();
            return false;
        }
        d.commit();
        m_centroidsLoaded = false;
    }
    Q_EMIT peopleChanged();
    return true;
}

int FaceStorage::splitFace(int faceId)
{
    int newId = 0;
    {
        QMutexLocker lock(&m_mutex);
        QSqlDatabase d = db();
        QSqlQuery q(d);
        q.exec(QStringLiteral("INSERT INTO people(name) VALUES('')"));
        newId = q.lastInsertId().toInt();
        q.prepare(QStringLiteral("UPDATE faces SET personId = ? WHERE id = ?"));
        q.addBindValue(newId);
        q.addBindValue(faceId);
        q.exec();
        q.exec(QStringLiteral("DELETE FROM people WHERE id NOT IN (SELECT DISTINCT personId FROM faces WHERE personId IS NOT NULL) AND name = ''"));
        m_centroidsLoaded = false;
    }
    Q_EMIT peopleChanged();
    return newId;
}
