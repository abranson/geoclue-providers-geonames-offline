/*
 * Copyright (C) 2026 Jolla Mobile Ltd
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#ifndef GEOCLUE_GEONAMES_PLACEDATABASE_H
#define GEOCLUE_GEONAMES_PLACEDATABASE_H

#include "accuracy.h"

#include <QtCore/QScopedPointer>
#include <QtCore/QString>

struct sqlite3;

class PlaceDatabase
{
public:
    struct Result {
        Address address;
        Accuracy accuracy;
        double distanceMetres;
    };

    explicit PlaceDatabase(const QString &path);
    ~PlaceDatabase();

    bool isAvailable() const;
    QString errorString() const;
    Result lookup(double latitude, double longitude, const Accuracy &positionAccuracy) const;

    static bool validCoordinates(double latitude, double longitude);

private:
    Q_DISABLE_COPY(PlaceDatabase)

    struct Country {
        qint64 id;
        QString code;
        QString name;
        bool valid;
    };

    struct Place {
        qint64 id;
        QString name;
        double latitude;
        double longitude;
        QString countryCode;
        QString admin1Code;
        QString admin2Code;
        qint64 population;
        double distanceMetres;
        bool valid;
    };

    Country containingCountry(double latitude, double longitude) const;
    Country countryByCode(const QString &code) const;
    Place nearestPlace(double latitude, double longitude,
                       const QString &countryCode, double maximumDistanceKm) const;
    QString adminName(const char *table, const QString &code) const;

    sqlite3 *m_database;
    QString m_error;
};

#endif
