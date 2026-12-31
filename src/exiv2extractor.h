/*
 * SPDX-FileCopyrightText: 2012-2015 Vishesh Handa <vhanda@kde.org>
 * SPDX-FileCopyrightText: 2021 Carl Schwan <carlschwan@kde.org>
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#ifndef EXIV2EXTRACTOR_H
#define EXIV2EXTRACTOR_H

#include <exiv2/exiv2.hpp>

#include <QAbstractListModel>
#include <QDateTime>

#include <QSize>
#include <optional>
#include <QObject>
#include <QSortFilterProxyModel>
#include <QString>
#include <QUrl>

#include <KFileItem>

#include <qqmlregistration.h>

enum class GroupRow {
    GeneralGroup,
    ExifGroup,
    IptcGroup,
    XmpGroup,
};

struct MetaInfoEntry {
    GroupRow group;
    QString key;
    QString label;
    QString value;
};

class Exiv2Extractor : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT

    Q_PROPERTY(QUrl filePath READ filePath WRITE setFilePath NOTIFY filePathChanged)
    Q_PROPERTY(bool favorite READ favorite NOTIFY favoriteChanged)
    Q_PROPERTY(int rating READ rating WRITE setRating NOTIFY filePathChanged)
    Q_PROPERTY(QString comment READ comment WRITE setComment NOTIFY filePathChanged)
    Q_PROPERTY(QStringList tags READ tags WRITE setTags NOTIFY filePathChanged)
    Q_PROPERTY(QDateTime dateTime READ dateTime NOTIFY filePathChanged)
    Q_PROPERTY(QString dateTimeText READ dateTimeText NOTIFY filePathChanged)
    Q_PROPERTY(QString mimeType READ mimeType NOTIFY filePathChanged)
    Q_PROPERTY(QString localPath READ localPath NOTIFY filePathChanged)
    Q_PROPERTY(bool hasLocation READ hasLocation NOTIFY filePathChanged)
    /*! "City, Country" as the indexer resolved it, empty if unknown */
    Q_PROPERTY(QString placeName READ placeName NOTIFY filePathChanged)
    Q_PROPERTY(double latitude READ gpsLatitude NOTIFY filePathChanged)
    Q_PROPERTY(double longitude READ gpsLongitude NOTIFY filePathChanged)
    Q_PROPERTY(QString cameraModel READ cameraModel NOTIFY filePathChanged)
    Q_PROPERTY(QString exposureSummary READ exposureSummary NOTIFY filePathChanged)
    Q_PROPERTY(QString resolutionText READ resolutionText NOTIFY filePathChanged)
    Q_PROPERTY(QString fileSizeText READ fileSizeText NOTIFY filePathChanged)

public:
    enum ExtraRoles {
        LabelRole = Qt::UserRole + 1,
        KeyRole,
        GroupRole,
        EnabledRole,
    };

    explicit Exiv2Extractor(QObject *parent = nullptr);
    ~Exiv2Extractor();

    void extract(const QString &filePath);
    Q_INVOKABLE void updateFavorite(const QString &filePath);
    Q_INVOKABLE void toggleFavorite(const QString &filePath);

    QHash<int, QByteArray> roleNames() const override;
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;

    QUrl filePath() const;
    void setFilePath(const QUrl &filePath)
    {
        extract(filePath.toLocalFile());
    }

    double gpsLatitude() const
    {
        return m_latitude;
    }
    double gpsLongitude() const
    {
        return m_longitude;
    }

    QDateTime dateTime() const
    {
        return m_dateTime;
    }

    QString placeName() const;

    bool hasLocation() const
    {
        return m_latitude != 0.0 && m_longitude != 0.0;
    }
    QString dateTimeText() const;
    QString mimeType() const
    {
        return m_item.mimetype();
    }
    QString localPath() const
    {
        return m_filePath;
    }
    QString cameraModel() const
    {
        return m_cameraModel;
    }
    // e.g. "f/1.8  1/120 s  ISO 100  26 mm"
    QString exposureSummary() const
    {
        return m_exposureSummary;
    }
    QString resolutionText() const
    {
        return m_resolutionText;
    }
    QString fileSizeText() const
    {
        return m_fileSizeText;
    }

    bool favorite() const
    {
        return m_favorite;
    }

    int rating() const
    {
        return m_rating;
    }

    QString comment() const
    {
        return m_comment;
    }

    QStringList tags() const
    {
        return m_tags;
    }

    void setRating(const int &rating);
    void setComment(const QString &comment);
    void setTags(const QStringList &tags);

    bool error() const;

Q_SIGNALS:
    void filePathChanged();
    void favoriteChanged();

private:
    double fetchGpsDouble(const Exiv2::ExifData &data, const char *name);
    QByteArray fetchByteArray(const Exiv2::ExifData &data, const char *name);

    QString m_filePath;
    KFileItem m_item;
    double m_latitude;
    double m_longitude;
    QDateTime m_dateTime;
    // Time zone the camera recorded, in seconds ahead of UTC
    std::optional<int> m_utcOffset;
    // Set for dates worked out from the file instead of read from the picture
    QString m_zoneName;
    bool m_hasTime = true;

public:
    QSize pixelSize() const
    {
        return {m_width, m_height};
    }

private:
    int m_height;
    int m_width;
    bool m_favorite;
    int m_rating;
    QString m_comment;
    QStringList m_tags;
    QString m_cameraModel;
    QString m_exposureSummary;
    QString m_resolutionText;
    QString m_fileSizeText;

    bool m_error;

    void initGeneralGroup(const KFileItem &item);
    void initExiv2Image(const Exiv2::Image *image);
    void initPhotoSummary(const Exiv2::ExifData &data);

    QList<MetaInfoEntry> m_entries;
};

class ExivFilterModel : public QSortFilterProxyModel
{
    Q_OBJECT
    QML_ELEMENT

public:
    ExivFilterModel();

    bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override
    {
        const QModelIndex index = sourceModel()->index(sourceRow, 0, sourceParent);
        const auto enabled =
            sourceModel()->data(index, Exiv2Extractor::EnabledRole).toBool() && !sourceModel()->data(index, Qt::DisplayRole).toString().isEmpty();
        return enabled;
    }
};

#endif // EXIV2EXTRACTOR_H
