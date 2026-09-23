/*
 * Copyright (C) 2026 Jolla Mobile Ltd
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#ifndef GEOCLUE_GEONAMES_HYBRISPOSITIONSOURCE_H
#define GEOCLUE_GEONAMES_HYBRISPOSITIONSOURCE_H

#include "positionsource.h"

#include <QtCore/QMetaObject>
#include <QtDBus/QDBusAbstractInterface>
#include <QtDBus/QDBusConnection>

class QDBusPendingCallWatcher;

class HybrisPositionInterface : public QDBusAbstractInterface
{
    Q_OBJECT

public:
    HybrisPositionInterface(const QString &service, const QString &path,
                            const QDBusConnection &connection, QObject *parent = 0);

signals:
    void PositionChanged(int fields, int timestamp, double latitude, double longitude,
                         double altitude, const Accuracy &accuracy);
};

class HybrisPositionSource : public PositionSource
{
    Q_OBJECT

public:
    explicit HybrisPositionSource(const QDBusConnection &connection, QObject *parent = 0);
    ~HybrisPositionSource();

    void start() Q_DECL_OVERRIDE;
    void stop() Q_DECL_OVERRIDE;

private slots:
    void positionChanged(int fields, int timestamp, double latitude, double longitude,
                         double altitude, const Accuracy &accuracy);
    void initialPositionFinished(QDBusPendingCallWatcher *watcher);

private:
    QDBusConnection m_connection;
    QString m_service;
    QString m_path;
    HybrisPositionInterface *m_positionInterface;
    QMetaObject::Connection m_positionConnection;
    bool m_started;
};

#endif
