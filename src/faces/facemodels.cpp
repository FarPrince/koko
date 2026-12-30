/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "facemodels.h"

#include <QFileInfo>

// ---- PeopleModel ----

PeopleModel::PeopleModel(QObject *parent)
    : QAbstractListModel(parent)
{
    connect(FaceStorage::instance(), &FaceStorage::peopleChanged, this, &PeopleModel::refresh);
    refresh();
}

int PeopleModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_people.size();
}

QVariant PeopleModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_people.size()) {
        return {};
    }
    const PersonInfo &p = m_people.at(index.row());
    switch (role) {
    case PersonIdRole:
        return p.id;
    case NameRole:
    case Qt::DisplayRole:
        return p.name;
    case PhotoCountRole:
        return p.photoCount;
    case AvatarRole:
        // The revision query makes the QML Image reload after merges/new faces.
        return QUrl(QStringLiteral("image://faces/person/%1?%2").arg(p.id).arg(m_revision));
    }
    return {};
}

QHash<int, QByteArray> PeopleModel::roleNames() const
{
    return {
        {PersonIdRole, "personId"},
        {NameRole, "name"},
        {PhotoCountRole, "photoCount"},
        {AvatarRole, "avatar"},
    };
}

void PeopleModel::setMinimumPhotos(int n)
{
    if (n == m_minimumPhotos) {
        return;
    }
    m_minimumPhotos = n;
    Q_EMIT minimumPhotosChanged();
    refresh();
}

void PeopleModel::refresh()
{
    beginResetModel();
    m_people = FaceStorage::instance()->people(m_minimumPhotos);
    ++m_revision;
    endResetModel();
    Q_EMIT countChanged();
}

void PeopleModel::rename(int personId, const QString &name)
{
    FaceStorage::instance()->renamePerson(personId, name); // triggers refresh via peopleChanged
}

void PeopleModel::merge(int sourceId, int targetId)
{
    FaceStorage::instance()->mergePeople(sourceId, targetId);
}

// ---- PersonImagesModel ----

PersonImagesModel::PersonImagesModel(QObject *parent)
    : QAbstractListModel(parent)
{
    connect(FaceStorage::instance(), &FaceStorage::peopleChanged, this, &PersonImagesModel::reload);
}

int PersonImagesModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_paths.size();
}

QVariant PersonImagesModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_paths.size()) {
        return {};
    }
    const QString &path = m_paths.at(index.row());
    switch (role) {
    case UrlRole:
        return QUrl::fromLocalFile(path);
    case FileNameRole:
    case Qt::DisplayRole:
        return QFileInfo(path).fileName();
    }
    return {};
}

QHash<int, QByteArray> PersonImagesModel::roleNames() const
{
    return {
        {UrlRole, "url"},
        {FileNameRole, "fileName"},
    };
}

void PersonImagesModel::setPersonId(int id)
{
    if (id == m_personId) {
        return;
    }
    m_personId = id;
    Q_EMIT personIdChanged();
    reload();
}

void PersonImagesModel::reload()
{
    beginResetModel();
    FaceStorage *s = FaceStorage::instance();
    m_paths = m_personId > 0 ? s->imagesForPerson(m_personId) : QStringList();
    const QString name = m_personId > 0 ? s->person(m_personId).name : QString();
    endResetModel();
    if (name != m_name) {
        m_name = name;
        Q_EMIT personNameChanged();
    }
    Q_EMIT countChanged();
}

// ---- FacesForImageModel ----

FacesForImageModel::FacesForImageModel(QObject *parent)
    : QAbstractListModel(parent)
{
    connect(FaceStorage::instance(), &FaceStorage::facesChanged, this, [this](const QString &path) {
        if (path == FaceStorage::keyForUrl(m_url)) {
            reload();
        }
    });
    connect(FaceStorage::instance(), &FaceStorage::peopleChanged, this, &FacesForImageModel::reload);
}

int FacesForImageModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_faces.size();
}

QVariant FacesForImageModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_faces.size()) {
        return {};
    }
    const FaceRecord &f = m_faces.at(index.row());
    switch (role) {
    case PersonIdRole:
        return f.personId;
    case NameRole:
    case Qt::DisplayRole:
        return m_names.value(f.personId);
    case AvatarRole:
        return QUrl(QStringLiteral("image://faces/face/%1").arg(f.id));
    case FaceIdRole:
        return f.id;
    }
    return {};
}

QHash<int, QByteArray> FacesForImageModel::roleNames() const
{
    return {
        {PersonIdRole, "personId"},
        {NameRole, "name"},
        {AvatarRole, "avatar"},
        {FaceIdRole, "faceId"},
    };
}

void FacesForImageModel::setUrl(const QUrl &url)
{
    if (url == m_url) {
        return;
    }
    m_url = url;
    Q_EMIT urlChanged();
    reload();
}

void FacesForImageModel::reload()
{
    beginResetModel();
    m_faces.clear();
    m_names.clear();
    if (m_url.isValid()) {
        FaceStorage *s = FaceStorage::instance();
        m_faces = s->facesForImage(FaceStorage::keyForUrl(m_url));
        for (const FaceRecord &f : std::as_const(m_faces)) {
            if (f.personId > 0 && !m_names.contains(f.personId)) {
                m_names.insert(f.personId, s->person(f.personId).name);
            }
        }
    }
    endResetModel();
    Q_EMIT countChanged();
}
