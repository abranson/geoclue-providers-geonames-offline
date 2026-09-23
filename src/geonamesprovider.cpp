/*
 * Copyright (C) 2026 Jolla Mobile Ltd
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "geonamesprovider.h"

#include "dbusadaptors.h"
#include "placedatabase.h"
#include "positionsource.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDebug>
#include <QtDBus/QDBusConnection>
#include <QtDBus/QDBusError>
#include <QtDBus/QDBusMessage>
#include <QtDBus/QDBusServiceWatcher>

namespace {

const int QuitIdleTime = 30000;
const char InvalidArgumentsError[] = "org.freedesktop.DBus.Error.InvalidArgs";
const char NotAvailableError[] = "org.freedesktop.Geoclue.Error.NotAvailable";

}

GeonamesProvider::GeonamesProvider(PlaceDatabase *database,
                                   PositionSource *positionSource,
                                   QObject *parent)
    : QObject(parent)
    , m_database(database)
    , m_positionSource(positionSource)
    , m_serviceWatcher(new QDBusServiceWatcher(this))
    , m_addressSourceStarted(false)
    , m_timestamp(0)
{
    new GeoclueAdaptor(this);
    new ReverseGeocodeAdaptor(this);
    new AddressAdaptor(this);

    m_serviceWatcher->setConnection(QDBusConnection::sessionBus());
    m_serviceWatcher->setWatchMode(QDBusServiceWatcher::WatchForUnregistration);
    connect(m_serviceWatcher, &QDBusServiceWatcher::serviceUnregistered,
            this, &GeonamesProvider::serviceUnregistered);
    connect(m_positionSource, &PositionSource::positionChanged,
            this, &GeonamesProvider::sourcePositionChanged);
    m_idleTimer.start(QuitIdleTime, this);
}

GeonamesProvider::~GeonamesProvider()
{
    stopAddressSource();
}

void GeonamesProvider::AddReference()
{
    if (!calledFromDBus())
        return;
    const QString service = message().service();
    if (m_references.isEmpty())
        m_idleTimer.stop();
    m_references[service] += 1;
    m_serviceWatcher->addWatchedService(service);
}

void GeonamesProvider::RemoveReference()
{
    if (!calledFromDBus())
        return;
    releaseService(message().service());
}

QString GeonamesProvider::GetProviderInfo(QString &description)
{
    description = tr("Offline GeoNames reverse-geocoding provider");
    return QStringLiteral("GeoNames Offline");
}

int GeonamesProvider::GetStatus()
{
    return m_database->isAvailable() ? StatusAvailable : StatusUnavailable;
}

void GeonamesProvider::SetOptions(const QVariantMap &options)
{
    Q_UNUSED(options)
}

Address GeonamesProvider::PositionToAddress(double latitude, double longitude,
                                            const Accuracy &positionAccuracy,
                                            Accuracy &addressAccuracy)
{
    if (!PlaceDatabase::validCoordinates(latitude, longitude)) {
        if (calledFromDBus())
            sendErrorReply(QString::fromLatin1(InvalidArgumentsError),
                           QStringLiteral("latitude or longitude is invalid"));
        addressAccuracy = Accuracy();
        return Address();
    }
    if (!ensureAvailable()) {
        addressAccuracy = Accuracy();
        return Address();
    }
    const PlaceDatabase::Result result = m_database->lookup(latitude, longitude,
                                                             positionAccuracy);
    addressAccuracy = result.accuracy;
    return result.address;
}

int GeonamesProvider::GetAddress(Address &address, Accuracy &accuracy)
{
    if (!ensureAvailable()) {
        address.clear();
        accuracy = Accuracy();
        return 0;
    }
    startAddressSource();
    address = m_address;
    accuracy = m_accuracy;
    return m_timestamp;
}

void GeonamesProvider::serviceUnregistered(const QString &service)
{
    if (m_references.remove(service) > 0)
        m_serviceWatcher->removeWatchedService(service);
    if (m_references.isEmpty()) {
        stopAddressSource();
        m_idleTimer.start(QuitIdleTime, this);
    }
}

void GeonamesProvider::sourcePositionChanged(int timestamp, double latitude, double longitude,
                                             const Accuracy &accuracy)
{
    if (!PlaceDatabase::validCoordinates(latitude, longitude))
        return;
    const PlaceDatabase::Result result = m_database->lookup(latitude, longitude, accuracy);
    m_timestamp = timestamp;
    m_address = result.address;
    m_accuracy = result.accuracy;
    emit AddressChanged(m_timestamp, m_address, m_accuracy);
}

void GeonamesProvider::timerEvent(QTimerEvent *event)
{
    if (event->timerId() == m_idleTimer.timerId()) {
        m_idleTimer.stop();
        QCoreApplication::quit();
    } else {
        QObject::timerEvent(event);
    }
}

void GeonamesProvider::startAddressSource()
{
    if (m_addressSourceStarted)
        return;
    m_addressSourceStarted = true;
    m_positionSource->start();
}

void GeonamesProvider::stopAddressSource()
{
    if (!m_addressSourceStarted)
        return;
    m_addressSourceStarted = false;
    m_positionSource->stop();
    m_timestamp = 0;
    m_address.clear();
    m_accuracy = Accuracy();
}

void GeonamesProvider::releaseService(const QString &service)
{
    const int count = m_references.value(service);
    if (count > 1) {
        m_references[service] = count - 1;
        return;
    }
    if (count == 1) {
        m_references.remove(service);
        m_serviceWatcher->removeWatchedService(service);
    }
    if (m_references.isEmpty()) {
        stopAddressSource();
        m_idleTimer.start(QuitIdleTime, this);
    }
}

bool GeonamesProvider::ensureAvailable()
{
    if (m_database->isAvailable())
        return true;
    if (calledFromDBus())
        sendErrorReply(QString::fromLatin1(NotAvailableError), m_database->errorString());
    return false;
}
