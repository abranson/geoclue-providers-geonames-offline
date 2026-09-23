/*
 * Copyright (C) 2026 Jolla Mobile Ltd
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#ifndef GEOCLUE_GEONAMES_PROVIDER_H
#define GEOCLUE_GEONAMES_PROVIDER_H

#include "accuracy.h"

#include <QtCore/QBasicTimer>
#include <QtCore/QHash>
#include <QtCore/QObject>
#include <QtCore/QVariantMap>
#include <QtDBus/QDBusContext>

class PlaceDatabase;
class PositionSource;
class QDBusServiceWatcher;

class GeonamesProvider : public QObject, protected QDBusContext
{
    Q_OBJECT

public:
    enum Status {
        StatusError = 0,
        StatusUnavailable = 1,
        StatusAcquiring = 2,
        StatusAvailable = 3
    };

    explicit GeonamesProvider(PlaceDatabase *database, PositionSource *positionSource,
                              QObject *parent = 0);
    ~GeonamesProvider();

    void AddReference();
    void RemoveReference();
    QString GetProviderInfo(QString &description);
    int GetStatus();
    void SetOptions(const QVariantMap &options);

    Address PositionToAddress(double latitude, double longitude,
                              const Accuracy &positionAccuracy,
                              Accuracy &addressAccuracy);
    int GetAddress(Address &address, Accuracy &accuracy);

signals:
    void StatusChanged(int status);
    void AddressChanged(int timestamp, const Address &address, const Accuracy &accuracy);

private slots:
    void serviceUnregistered(const QString &service);
    void sourcePositionChanged(int timestamp, double latitude, double longitude,
                               const Accuracy &accuracy);

protected:
    void timerEvent(QTimerEvent *event) Q_DECL_OVERRIDE;

private:
    void startAddressSource();
    void stopAddressSource();
    void releaseService(const QString &service);
    bool ensureAvailable();

    PlaceDatabase *m_database;
    PositionSource *m_positionSource;
    QDBusServiceWatcher *m_serviceWatcher;
    QHash<QString, int> m_references;
    QBasicTimer m_idleTimer;
    bool m_addressSourceStarted;
    int m_timestamp;
    Address m_address;
    Accuracy m_accuracy;
};

#endif
