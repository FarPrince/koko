/*
 * SPDX-FileCopyrightText: 2026 FarPrince
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "contactnames.h"
#include <QDebug>

#ifdef KOKO_HAVE_AKONADI
#include <Akonadi/Collection>
#include <Akonadi/CollectionFetchJob>
#include <Akonadi/CollectionFetchScope>
#include <Akonadi/Item>
#include <Akonadi/ItemFetchJob>
#include <Akonadi/ItemFetchScope>
#include <Akonadi/ServerManager>
#include <KContacts/Addressee>
#endif

ContactNames::ContactNames(QObject *parent)
    : QObject(parent)
{
}

QStringList ContactNames::names() const
{
    return m_names;
}

void ContactNames::publish()
{
    QStringList names(m_found.cbegin(), m_found.cend());
    names.sort(Qt::CaseInsensitive);
    if (names != m_names) {
        m_names = names;
        Q_EMIT namesChanged();
    }
}

void ContactNames::load()
{
#ifdef KOKO_HAVE_AKONADI
    qWarning() << "CONTACTS state" << int(Akonadi::ServerManager::state()) << "pending" << m_pending;
    // Only ask a server that is already there: naming a face is no reason to start one
    if (m_pending > 0 || Akonadi::ServerManager::state() != Akonadi::ServerManager::Running) {
        return;
    }
    m_found.clear();
    m_pending = 1;

    auto collections = new Akonadi::CollectionFetchJob(Akonadi::Collection::root(), Akonadi::CollectionFetchJob::Recursive, this);
    collections->fetchScope().setContentMimeTypes({KContacts::Addressee::mimeType()});
    connect(collections, &KJob::result, this, [this, collections] {
        qWarning() << "CONTACTS collections" << collections->error() << collections->errorString() << collections->collections().size();
        const auto found = collections->error() ? Akonadi::Collection::List() : collections->collections();
        for (const Akonadi::Collection &collection : found) {
            if (!collection.contentMimeTypes().contains(KContacts::Addressee::mimeType())) {
                continue;
            }
            ++m_pending;
            auto items = new Akonadi::ItemFetchJob(collection, this);
            items->fetchScope().fetchFullPayload();
            connect(items, &KJob::result, this, [this, items] {
                qWarning() << "CONTACTS items" << items->error() << items->errorString() << items->items().size();
                const auto contacts = items->error() ? Akonadi::Item::List() : items->items();
                for (const Akonadi::Item &item : contacts) {
                    if (!item.hasPayload<KContacts::Addressee>()) {
                        continue;
                    }
                    const QString name = item.payload<KContacts::Addressee>().realName().simplified();
                    if (!name.isEmpty()) {
                        m_found.insert(name);
                    }
                }
                if (--m_pending == 0) {
                    publish();
                }
            });
        }
        if (--m_pending == 0) {
            publish();
        }
    });
#endif
}

#include "moc_contactnames.cpp"
