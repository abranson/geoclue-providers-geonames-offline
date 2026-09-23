/*
 * Copyright (C) 2026 Jolla Mobile Ltd
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "accuracy.h"
#include "geonamesprovider.h"
#include "hybrispositionsource.h"
#include "placedatabase.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDebug>
#include <QtDBus/QDBusConnection>
#include <QtDBus/QDBusMetaType>

namespace {

const char DefaultDatabasePath[] =
        "/usr/share/geoclue-provider-geonames-offline/geonames.sqlite";
const char Service[] = "org.freedesktop.Geoclue.Providers.GeonamesOffline";
const char ObjectPath[] = "/org/freedesktop/Geoclue/Providers/GeonamesOffline";

QString databasePath()
{
    const QByteArray overridePath = qgetenv("GEOCLUE_GEONAMES_DATABASE");
    return overridePath.isEmpty() ? QString::fromLatin1(DefaultDatabasePath)
                                  : QString::fromLocal8Bit(overridePath);
}

}

int main(int argc, char *argv[])
{
    QCoreApplication application(argc, argv);
    application.setApplicationName(QStringLiteral("geoclue-geonames-offline"));

    qRegisterMetaType<Accuracy>();
    qRegisterMetaType<Address>();
    qDBusRegisterMetaType<Accuracy>();
    qDBusRegisterMetaType<Address>();

    QDBusConnection connection = QDBusConnection::sessionBus();
    if (!connection.isConnected()) {
        qCritical() << "Unable to connect to the session D-Bus";
        return 1;
    }

    PlaceDatabase database(databasePath());
    if (!database.isAvailable())
        qWarning() << "Offline GeoNames database is unavailable:" << database.errorString();
    HybrisPositionSource positionSource(connection);
    GeonamesProvider provider(&database, &positionSource);

    if (!connection.registerObject(QString::fromLatin1(ObjectPath), &provider)) {
        qCritical() << "Unable to register" << ObjectPath;
        return 1;
    }
    if (!connection.registerService(QString::fromLatin1(Service))) {
        qCritical() << "Unable to register" << Service;
        return 1;
    }
    return application.exec();
}
