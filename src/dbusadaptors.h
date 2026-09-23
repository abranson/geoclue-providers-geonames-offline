/*
 * Copyright (C) 2026 Jolla Mobile Ltd
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#ifndef GEOCLUE_GEONAMES_DBUSADAPTORS_H
#define GEOCLUE_GEONAMES_DBUSADAPTORS_H

#include "accuracy.h"

#include <QtCore/QVariantMap>
#include <QtDBus/QDBusAbstractAdaptor>

class GeonamesProvider;

class GeoclueAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Geoclue")
    Q_CLASSINFO("D-Bus Introspection", ""
                "  <interface name=\"org.freedesktop.Geoclue\">\n"
                "    <method name=\"RemoveReference\"/>\n"
                "    <method name=\"AddReference\"/>\n"
                "    <method name=\"SetOptions\">\n"
                "      <arg direction=\"in\" type=\"a{sv}\" name=\"options\"/>\n"
                "      <annotation name=\"org.qtproject.QtDBus.QtTypeName.In0\" value=\"QVariantMap\"/>\n"
                "    </method>\n"
                "    <method name=\"GetStatus\"><arg direction=\"out\" type=\"i\" name=\"status\"/></method>\n"
                "    <method name=\"GetProviderInfo\">\n"
                "      <arg direction=\"out\" type=\"s\" name=\"name\"/>\n"
                "      <arg direction=\"out\" type=\"s\" name=\"description\"/>\n"
                "    </method>\n"
                "    <signal name=\"StatusChanged\"><arg type=\"i\" name=\"status\"/></signal>\n"
                "  </interface>\n")

public:
    explicit GeoclueAdaptor(GeonamesProvider *parent);

public slots:
    void AddReference();
    void RemoveReference();
    QString GetProviderInfo(QString &description);
    int GetStatus();
    void SetOptions(const QVariantMap &options);

signals:
    void StatusChanged(int status);

private:
    GeonamesProvider *provider() const;
};

class ReverseGeocodeAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Geoclue.ReverseGeocode")
    Q_CLASSINFO("D-Bus Introspection", ""
                "  <interface name=\"org.freedesktop.Geoclue.ReverseGeocode\">\n"
                "    <method name=\"PositionToAddress\">\n"
                "      <arg direction=\"in\" type=\"d\" name=\"latitude\"/>\n"
                "      <arg direction=\"in\" type=\"d\" name=\"longitude\"/>\n"
                "      <arg direction=\"in\" type=\"(idd)\" name=\"position_accuracy\"/>\n"
                "      <annotation name=\"org.qtproject.QtDBus.QtTypeName.In2\" value=\"Accuracy\"/>\n"
                "      <arg direction=\"out\" type=\"a{ss}\" name=\"address\"/>\n"
                "      <annotation name=\"org.qtproject.QtDBus.QtTypeName.Out0\" value=\"Address\"/>\n"
                "      <arg direction=\"out\" type=\"(idd)\" name=\"address_accuracy\"/>\n"
                "      <annotation name=\"org.qtproject.QtDBus.QtTypeName.Out1\" value=\"Accuracy\"/>\n"
                "    </method>\n"
                "  </interface>\n")

public:
    explicit ReverseGeocodeAdaptor(GeonamesProvider *parent);

public slots:
    Address PositionToAddress(double latitude, double longitude,
                              const Accuracy &positionAccuracy,
                              Accuracy &addressAccuracy);

private:
    GeonamesProvider *provider() const;
};

class AddressAdaptor : public QDBusAbstractAdaptor
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.Geoclue.Address")
    Q_CLASSINFO("D-Bus Introspection", ""
                "  <interface name=\"org.freedesktop.Geoclue.Address\">\n"
                "    <method name=\"GetAddress\">\n"
                "      <arg direction=\"out\" type=\"i\" name=\"timestamp\"/>\n"
                "      <arg direction=\"out\" type=\"a{ss}\" name=\"address\"/>\n"
                "      <annotation name=\"org.qtproject.QtDBus.QtTypeName.Out1\" value=\"Address\"/>\n"
                "      <arg direction=\"out\" type=\"(idd)\" name=\"accuracy\"/>\n"
                "      <annotation name=\"org.qtproject.QtDBus.QtTypeName.Out2\" value=\"Accuracy\"/>\n"
                "    </method>\n"
                "    <signal name=\"AddressChanged\">\n"
                "      <arg type=\"i\" name=\"timestamp\"/>\n"
                "      <arg type=\"a{ss}\" name=\"address\"/>\n"
                "      <annotation name=\"org.qtproject.QtDBus.QtTypeName.In1\" value=\"Address\"/>\n"
                "      <arg type=\"(idd)\" name=\"accuracy\"/>\n"
                "      <annotation name=\"org.qtproject.QtDBus.QtTypeName.In2\" value=\"Accuracy\"/>\n"
                "    </signal>\n"
                "  </interface>\n")

public:
    explicit AddressAdaptor(GeonamesProvider *parent);

public slots:
    int GetAddress(Address &address, Accuracy &accuracy);

signals:
    void AddressChanged(int timestamp, const Address &address, const Accuracy &accuracy);

private:
    GeonamesProvider *provider() const;
};

#endif
