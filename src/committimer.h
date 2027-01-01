/*
 * SPDX-FileCopyrightText: (C) 2015 Vishesh Handa <vhanda@kde.org>
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#ifndef KOKO_COMMITTIMER_H
#define KOKO_COMMITTIMER_H

#include <QObject>
#include <QTimer>

namespace Koko
{
class CommitTimer : public QObject
{
    Q_OBJECT
public:
    static constexpr int s_firstCommit = 3000;
    static constexpr int s_longestCommit = 24000;

    explicit CommitTimer(QObject *parent = nullptr);

public slots:
    void start();
    //! How long to gather changes before the next timeout
    void setInterval(int msec);

signals:
    void timeout();

private:
    QTimer m_timer;
};
}

#endif // KOKO_COMMITTIMER_H
