/*
 * Copyright (C) 2026 Jolla Mobile Ltd
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "hybrispositionsource.h"

#include <QtCore/QByteArray>
#include <QtDBus/QDBusInterface>
#include <QtDBus/QDBusPendingCallWatcher>
#include <QtDBus/QDBusPendingReply>

namespace {

const int LatitudePresent = 0x01;
const int LongitudePresent = 0x02;
const char CommonInterface[] = "org.freedesktop.Geoclue";
const char PositionInterface[] = "org.freedesktop.Geoclue.Position";
const char DefaultService[] = "org.freedesktop.Geoclue.Providers.Hybris";
const char DefaultPath[] = "/org/freedesktop/Geoclue/Providers/Hybris";

QString environmentOrDefault(const char *name, const char *defaultValue)
{
    const QByteArray value = qgetenv(name);
    return value.isEmpty() ? QString::fromLatin1(defaultValue) : QString::fromLocal8Bit(value);
}

}

HybrisPositionInterface::HybrisPositionInterface(const QString &service, const QString &path,
                                                 const QDBusConnection &connection,
                                                 QObject *parent)
    : QDBusAbstractInterface(service, path, PositionInterface, connection, parent)
{
}

HybrisPositionSource::HybrisPositionSource(const QDBusConnection &connection, QObject *parent)
    : PositionSource(parent)
    , m_connection(connection)
    , m_service(environmentOrDefault("GEOCLUE_GEONAMES_HYBRIS_SERVICE", DefaultService))
    , m_path(environmentOrDefault("GEOCLUE_GEONAMES_HYBRIS_PATH", DefaultPath))
    , m_positionInterface(new HybrisPositionInterface(m_service, m_path, connection, this))
    , m_started(false)
{
}

HybrisPositionSource::~HybrisPositionSource()
{
    stop();
}

void HybrisPositionSource::start()
{
    if (m_started)
        return;
    m_started = true;

    m_positionConnection = connect(m_positionInterface,
                                   &HybrisPositionInterface::PositionChanged,
                                   this, &HybrisPositionSource::positionChanged);

    QDBusInterface lifecycle(m_service, m_path, QString::fromLatin1(CommonInterface), m_connection);
    lifecycle.asyncCall(QStringLiteral("AddReference"));

    QDBusPendingCallWatcher *watcher = new QDBusPendingCallWatcher(
                m_positionInterface->asyncCall(QStringLiteral("GetPosition")), this);
    connect(watcher, &QDBusPendingCallWatcher::finished,
            this, &HybrisPositionSource::initialPositionFinished);
}

void HybrisPositionSource::stop()
{
    if (!m_started)
        return;
    m_started = false;
    disconnect(m_positionConnection);
    m_positionConnection = QMetaObject::Connection();
    QDBusInterface lifecycle(m_service, m_path, QString::fromLatin1(CommonInterface), m_connection);
    lifecycle.asyncCall(QStringLiteral("RemoveReference"));
}

void HybrisPositionSource::positionChanged(int fields, int timestamp,
                                           double latitude, double longitude,
                                           double altitude, const Accuracy &accuracy)
{
    Q_UNUSED(altitude)
    if (!m_started || (fields & (LatitudePresent | LongitudePresent))
            != (LatitudePresent | LongitudePresent))
        return;
    emit PositionSource::positionChanged(timestamp, latitude, longitude, accuracy);
}

void HybrisPositionSource::initialPositionFinished(QDBusPendingCallWatcher *watcher)
{
    QDBusPendingReply<int, int, double, double, double, Accuracy> reply = *watcher;
    watcher->deleteLater();
    if (!m_started || reply.isError())
        return;
    positionChanged(reply.argumentAt<0>(), reply.argumentAt<1>(), reply.argumentAt<2>(),
                    reply.argumentAt<3>(), reply.argumentAt<4>(), reply.argumentAt<5>());
}
