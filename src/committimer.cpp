/*
 * SPDX-FileCopyrightText: (C) 2015 Vishesh Handa <vhanda@kde.org>
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "committimer.h"

using namespace Koko;

CommitTimer::CommitTimer(QObject *parent)
    : QObject(parent)
{
    // Every update reloads the views, so they are spaced out while pictures keep arriving
    m_timer.setSingleShot(true);
    m_timer.setInterval(s_firstCommit);
    connect(&m_timer, &QTimer::timeout, this, &CommitTimer::timeout);
}

void CommitTimer::setInterval(int msec)
{
    m_timer.setInterval(msec);
}

void CommitTimer::start()
{
    if (!m_timer.isActive()) {
        m_timer.start();
    }
}
