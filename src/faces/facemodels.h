/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QAbstractListModel>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

#include "facestorage.h"

/*! List of recognised people. Roles: personId, name, photoCount, avatar (image://faces/person/<id>). */
class PeopleModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(int minimumPhotos READ minimumPhotos WRITE setMinimumPhotos NOTIFY minimumPhotosChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Roles {
        PersonIdRole = Qt::UserRole + 1,
        NameRole,
        PhotoCountRole,
        AvatarRole,
    };
    explicit PeopleModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int minimumPhotos() const { return m_minimumPhotos; }
    void setMinimumPhotos(int n);

    Q_INVOKABLE void rename(int personId, const QString &name);
    Q_INVOKABLE void merge(int sourceId, int targetId);
    Q_INVOKABLE void refresh();

Q_SIGNALS:
    void minimumPhotosChanged();
    void countChanged();

private:
    QList<PersonInfo> m_people;
    int m_minimumPhotos = 1;
    int m_revision = 0;
};

/*! Images in which a given person appears. Roles: url, fileName, display. */
class PersonImagesModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(int personId READ personId WRITE setPersonId NOTIFY personIdChanged)
    Q_PROPERTY(QString personName READ personName NOTIFY personNameChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Roles {
        UrlRole = Qt::UserRole + 1,
        FileNameRole,
    };
    explicit PersonImagesModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int personId() const { return m_personId; }
    void setPersonId(int id);
    QString personName() const { return m_name; }

Q_SIGNALS:
    void personIdChanged();
    void personNameChanged();
    void countChanged();

private:
    void reload();
    int m_personId = 0;
    QString m_name;
    QStringList m_paths;
};

/*! Faces found in one image (for the viewer's details pane). Roles: personId, name, avatar, faceId. */
class FacesForImageModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QUrl url READ url WRITE setUrl NOTIFY urlChanged)
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)

public:
    enum Roles {
        PersonIdRole = Qt::UserRole + 1,
        NameRole,
        AvatarRole,
        FaceIdRole,
    };
    explicit FacesForImageModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QUrl url() const { return m_url; }
    void setUrl(const QUrl &url);

Q_SIGNALS:
    void urlChanged();
    void countChanged();

private:
    void reload();
    QUrl m_url;
    QList<FaceRecord> m_faces;
    QHash<int, QString> m_names;
};
