/*
 * Copyright (C) 2026 Jolla Mobile Ltd
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "dbusadaptors.h"

#include "geonamesprovider.h"

GeoclueAdaptor::GeoclueAdaptor(GeonamesProvider *parent)
    : QDBusAbstractAdaptor(parent)
{
    setAutoRelaySignals(true);
}

GeonamesProvider *GeoclueAdaptor::provider() const
{
    return static_cast<GeonamesProvider *>(parent());
}

void GeoclueAdaptor::AddReference()
{
    provider()->AddReference();
}

void GeoclueAdaptor::RemoveReference()
{
    provider()->RemoveReference();
}

QString GeoclueAdaptor::GetProviderInfo(QString &description)
{
    return provider()->GetProviderInfo(description);
}

int GeoclueAdaptor::GetStatus()
{
    return provider()->GetStatus();
}

void GeoclueAdaptor::SetOptions(const QVariantMap &options)
{
    provider()->SetOptions(options);
}

ReverseGeocodeAdaptor::ReverseGeocodeAdaptor(GeonamesProvider *parent)
    : QDBusAbstractAdaptor(parent)
{
}

GeonamesProvider *ReverseGeocodeAdaptor::provider() const
{
    return static_cast<GeonamesProvider *>(parent());
}

Address ReverseGeocodeAdaptor::PositionToAddress(double latitude, double longitude,
                                                 const Accuracy &positionAccuracy,
                                                 Accuracy &addressAccuracy)
{
    return provider()->PositionToAddress(latitude, longitude, positionAccuracy,
                                         addressAccuracy);
}

AddressAdaptor::AddressAdaptor(GeonamesProvider *parent)
    : QDBusAbstractAdaptor(parent)
{
    setAutoRelaySignals(true);
}

GeonamesProvider *AddressAdaptor::provider() const
{
    return static_cast<GeonamesProvider *>(parent());
}

int AddressAdaptor::GetAddress(Address &address, Accuracy &accuracy)
{
    return provider()->GetAddress(address, accuracy);
}
