/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QObject>
#include <QSet>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

/*!
 * The names in the user's KDE address books (Akonadi, as used by Merkuro), offered as
 * suggestions when naming a face. Read on request, kept in memory only and never written.
 * Stays empty when built without Akonadi or when Akonadi is not running.
 */
class ContactNames : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QStringList names READ names NOTIFY namesChanged)

public:
    explicit ContactNames(QObject *parent = nullptr);

    QStringList names() const;

    //! Reads the address books again
    Q_INVOKABLE void load();

Q_SIGNALS:
    void namesChanged();

private:
    void publish();

    QStringList m_names;
    QSet<QString> m_found;
    int m_pending = 0;
};
