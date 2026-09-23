/*
 * Copyright (C) 2026 Jolla Mobile Ltd
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "placedatabase.h"
#include "sqlite3_compat.h"

#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonParseError>
#include <QtCore/QSet>
#include <QtCore/QtGlobal>

#include <cmath>

namespace {

const int AccuracyNone = 0;
const int AccuracyCountry = 1;
const int AccuracyLocality = 3;
const double EarthRadiusMetres = 6371008.8;
const double LandMaximumDistanceKm = 100.0;
const double OceanMaximumDistanceKm = 25.0;
const double Pi = 3.14159265358979323846;

double radians(double degrees)
{
    return degrees * Pi / 180.0;
}

double distanceMetres(double latitude1, double longitude1,
                      double latitude2, double longitude2)
{
    const double latitudeDelta = radians(latitude2 - latitude1);
    const double longitudeDelta = radians(longitude2 - longitude1);
    const double first = std::sin(latitudeDelta / 2.0);
    const double second = std::sin(longitudeDelta / 2.0);
    const double value = first * first
            + std::cos(radians(latitude1)) * std::cos(radians(latitude2))
            * second * second;
    return 2.0 * EarthRadiusMetres * std::asin(std::sqrt(qMin(1.0, value)));
}

bool pointOnSegment(double x, double y, double x1, double y1, double x2, double y2)
{
    const double cross = (y - y1) * (x2 - x1) - (x - x1) * (y2 - y1);
    if (qAbs(cross) > 1e-10)
        return false;
    return x >= qMin(x1, x2) - 1e-10 && x <= qMax(x1, x2) + 1e-10
            && y >= qMin(y1, y2) - 1e-10 && y <= qMax(y1, y2) + 1e-10;
}

bool ringContains(const QJsonArray &ring, double latitude, double longitude)
{
    if (ring.size() < 4)
        return false;

    bool inside = false;
    int previous = ring.size() - 1;
    for (int current = 0; current < ring.size(); ++current) {
        const QJsonArray currentPoint = ring.at(current).toArray();
        const QJsonArray previousPoint = ring.at(previous).toArray();
        if (currentPoint.size() < 2 || previousPoint.size() < 2) {
            previous = current;
            continue;
        }
        const double currentX = currentPoint.at(0).toDouble();
        const double currentY = currentPoint.at(1).toDouble();
        const double previousX = previousPoint.at(0).toDouble();
        const double previousY = previousPoint.at(1).toDouble();
        if (pointOnSegment(longitude, latitude,
                           previousX, previousY, currentX, currentY))
            return true;
        const bool crosses = ((currentY > latitude) != (previousY > latitude))
                && longitude < (previousX - currentX) * (latitude - currentY)
                / (previousY - currentY) + currentX;
        if (crosses)
            inside = !inside;
        previous = current;
    }
    return inside;
}

bool polygonContains(const QByteArray &json, double latitude, double longitude)
{
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(json, &error);
    if (error.error != QJsonParseError::NoError || !document.isArray())
        return false;
    const QJsonArray rings = document.array();
    if (rings.isEmpty() || !ringContains(rings.first().toArray(), latitude, longitude))
        return false;
    for (int index = 1; index < rings.size(); ++index) {
        if (ringContains(rings.at(index).toArray(), latitude, longitude))
            return false;
    }
    return true;
}

QString columnText(sqlite3_stmt *statement, int column)
{
    const unsigned char *value = sqlite3_column_text(statement, column);
    return value ? QString::fromUtf8(reinterpret_cast<const char *>(value)) : QString();
}

double usefulHorizontalAccuracy(const Accuracy &accuracy)
{
    return qIsFinite(accuracy.horizontal()) && accuracy.horizontal() > 0.0
            ? accuracy.horizontal() : 0.0;
}

}

PlaceDatabase::PlaceDatabase(const QString &path)
    : m_database(0)
{
    const QByteArray encodedPath = path.toLocal8Bit();
    const int result = sqlite3_open_v2(encodedPath.constData(), &m_database,
                                       SQLITE_OPEN_READONLY | SQLITE_OPEN_NOMUTEX, 0);
    if (result != SQLITE_OK) {
        m_error = m_database ? QString::fromUtf8(sqlite3_errmsg(m_database))
                             : QStringLiteral("unable to open database");
        if (m_database) {
            sqlite3_close(m_database);
            m_database = 0;
        }
        return;
    }

    sqlite3_stmt *statement = 0;
    if (sqlite3_prepare_v2(m_database,
                           "SELECT value FROM metadata WHERE key='schema_version'", -1,
                           &statement, 0) != SQLITE_OK
            || sqlite3_step(statement) != SQLITE_ROW
            || columnText(statement, 0) != QStringLiteral("1")) {
        m_error = QStringLiteral("missing or incompatible schema");
    }
    sqlite3_finalize(statement);

    statement = 0;
    if (m_error.isEmpty()
            && (sqlite3_prepare_v2(m_database, "PRAGMA quick_check(1)", -1, &statement, 0)
                != SQLITE_OK
                || sqlite3_step(statement) != SQLITE_ROW
                || columnText(statement, 0) != QStringLiteral("ok"))) {
        m_error = QStringLiteral("database integrity check failed");
    }
    sqlite3_finalize(statement);

    if (!m_error.isEmpty()) {
        sqlite3_close(m_database);
        m_database = 0;
    }
}

PlaceDatabase::~PlaceDatabase()
{
    if (m_database)
        sqlite3_close(m_database);
}

bool PlaceDatabase::isAvailable() const
{
    return m_database != 0;
}

QString PlaceDatabase::errorString() const
{
    return m_error;
}

bool PlaceDatabase::validCoordinates(double latitude, double longitude)
{
    return qIsFinite(latitude) && qIsFinite(longitude)
            && latitude >= -90.0 && latitude <= 90.0
            && longitude >= -180.0 && longitude <= 180.0;
}

PlaceDatabase::Country PlaceDatabase::containingCountry(double latitude, double longitude) const
{
    Country none = { 0, QString(), QString(), false };
    static const char query[] =
            "SELECT c.id,c.code,c.name,p.polygon_json "
            "FROM country_rtree r "
            "JOIN country_parts p ON p.id=r.id "
            "JOIN countries c ON c.id=p.country_id "
            "WHERE r.min_latitude<=?1 AND r.max_latitude>=?1 "
            "AND r.min_longitude<=?2 AND r.max_longitude>=?2 "
            "ORDER BY c.code,p.id";

    const double longitudes[] = { longitude, longitude - 360.0, longitude + 360.0 };
    for (unsigned index = 0; index < sizeof(longitudes) / sizeof(longitudes[0]); ++index) {
        sqlite3_stmt *statement = 0;
        if (sqlite3_prepare_v2(m_database, query, -1, &statement, 0) != SQLITE_OK)
            continue;
        sqlite3_bind_double(statement, 1, latitude);
        sqlite3_bind_double(statement, 2, longitudes[index]);
        while (sqlite3_step(statement) == SQLITE_ROW) {
            const QByteArray polygon(reinterpret_cast<const char *>(sqlite3_column_text(statement, 3)));
            if (polygonContains(polygon, latitude, longitudes[index])) {
                Country country = {
                    sqlite3_column_int64(statement, 0),
                    columnText(statement, 1),
                    columnText(statement, 2),
                    true
                };
                sqlite3_finalize(statement);
                return country;
            }
        }
        sqlite3_finalize(statement);
    }
    return none;
}

PlaceDatabase::Country PlaceDatabase::countryByCode(const QString &code) const
{
    Country result = { 0, QString(), QString(), false };
    sqlite3_stmt *statement = 0;
    if (sqlite3_prepare_v2(m_database,
                           "SELECT id,code,name FROM countries WHERE code=?1", -1,
                           &statement, 0) == SQLITE_OK) {
        sqlite3_bind_text(statement, 1, code.toUtf8().constData(), -1, SQLITE_TRANSIENT);
        if (sqlite3_step(statement) == SQLITE_ROW) {
            result.id = sqlite3_column_int64(statement, 0);
            result.code = columnText(statement, 1);
            result.name = columnText(statement, 2);
            result.valid = true;
        }
    }
    sqlite3_finalize(statement);
    return result;
}

PlaceDatabase::Place PlaceDatabase::nearestPlace(double latitude, double longitude,
                                                  const QString &countryCode,
                                                  double maximumDistanceKm) const
{
    Place best = { 0, QString(), 0.0, 0.0, QString(), QString(), QString(), 0, 0.0, false };
    const double latitudeRange = maximumDistanceKm / 110.574;
    const double cosine = qAbs(std::cos(radians(latitude)));
    const double longitudeRange = cosine < 1e-6
            ? 180.0 : qMin(180.0, maximumDistanceKm / (111.320 * cosine));
    const double queryLongitudes[] = { longitude, longitude - 360.0, longitude + 360.0 };
    QSet<qint64> seen;
    static const char query[] =
            "SELECT p.id,p.name,p.latitude,p.longitude,p.country_code,"
            "p.admin1_code,p.admin2_code,p.population "
            "FROM place_rtree r JOIN places p ON p.id=r.id "
            "WHERE r.min_latitude>=?1 AND r.max_latitude<=?2 "
            "AND r.min_longitude>=?3 AND r.max_longitude<=?4 "
            "AND (?5='' OR p.country_code=?5) ORDER BY p.id";

    for (unsigned index = 0; index < sizeof(queryLongitudes) / sizeof(queryLongitudes[0]); ++index) {
        sqlite3_stmt *statement = 0;
        if (sqlite3_prepare_v2(m_database, query, -1, &statement, 0) != SQLITE_OK)
            continue;
        sqlite3_bind_double(statement, 1, qMax(-90.0, latitude - latitudeRange));
        sqlite3_bind_double(statement, 2, qMin(90.0, latitude + latitudeRange));
        sqlite3_bind_double(statement, 3, queryLongitudes[index] - longitudeRange);
        sqlite3_bind_double(statement, 4, queryLongitudes[index] + longitudeRange);
        sqlite3_bind_text(statement, 5, countryCode.toUtf8().constData(), -1, SQLITE_TRANSIENT);
        while (sqlite3_step(statement) == SQLITE_ROW) {
            const qint64 id = sqlite3_column_int64(statement, 0);
            if (seen.contains(id))
                continue;
            seen.insert(id);
            const double placeLatitude = sqlite3_column_double(statement, 2);
            const double placeLongitude = sqlite3_column_double(statement, 3);
            const double distance = distanceMetres(latitude, longitude,
                                                   placeLatitude, placeLongitude);
            if (distance > maximumDistanceKm * 1000.0)
                continue;
            const qint64 population = sqlite3_column_int64(statement, 7);
            const bool betterDistance = !best.valid || distance < best.distanceMetres - 1e-6;
            const bool sameDistance = best.valid && qAbs(distance - best.distanceMetres) <= 1e-6;
            const bool betterTie = sameDistance
                    && (population > best.population
                        || (population == best.population && id < best.id));
            if (betterDistance || betterTie) {
                best.id = id;
                best.name = columnText(statement, 1);
                best.latitude = placeLatitude;
                best.longitude = placeLongitude;
                best.countryCode = columnText(statement, 4);
                best.admin1Code = columnText(statement, 5);
                best.admin2Code = columnText(statement, 6);
                best.population = population;
                best.distanceMetres = distance;
                best.valid = true;
            }
        }
        sqlite3_finalize(statement);
    }
    return best;
}

QString PlaceDatabase::adminName(const char *table, const QString &code) const
{
    if (code.isEmpty())
        return QString();
    const QByteArray query = QByteArray("SELECT name FROM ") + table + " WHERE code=?1";
    sqlite3_stmt *statement = 0;
    QString result;
    if (sqlite3_prepare_v2(m_database, query.constData(), -1, &statement, 0) == SQLITE_OK) {
        sqlite3_bind_text(statement, 1, code.toUtf8().constData(), -1, SQLITE_TRANSIENT);
        if (sqlite3_step(statement) == SQLITE_ROW)
            result = columnText(statement, 0);
    }
    sqlite3_finalize(statement);
    return result;
}

PlaceDatabase::Result PlaceDatabase::lookup(double latitude, double longitude,
                                            const Accuracy &positionAccuracy) const
{
    Result result = { Address(), Accuracy(), 0.0 };
    if (!m_database || !validCoordinates(latitude, longitude))
        return result;

    Country country = containingCountry(latitude, longitude);
    const double maximumDistance = country.valid ? LandMaximumDistanceKm : OceanMaximumDistanceKm;
    const Place place = nearestPlace(latitude, longitude,
                                     country.valid ? country.code : QString(), maximumDistance);
    if (place.valid && !country.valid)
        country = countryByCode(place.countryCode);

    if (country.valid) {
        result.address.insert(QStringLiteral("country"), country.name);
        result.address.insert(QStringLiteral("countrycode"), country.code);
        result.accuracy = Accuracy(AccuracyCountry,
                                   usefulHorizontalAccuracy(positionAccuracy), 0.0);
    }
    if (place.valid) {
        result.address.insert(QStringLiteral("locality"), place.name);
        const QString region = adminName("admin1",
                                         place.countryCode + QLatin1Char('.') + place.admin1Code);
        if (!region.isEmpty())
            result.address.insert(QStringLiteral("region"), region);
        const QString area = adminName("admin2",
                                       place.countryCode + QLatin1Char('.') + place.admin1Code
                                       + QLatin1Char('.') + place.admin2Code);
        if (!area.isEmpty())
            result.address.insert(QStringLiteral("area"), area);
        result.distanceMetres = place.distanceMetres;
        result.accuracy = Accuracy(AccuracyLocality,
                                   qMax(usefulHorizontalAccuracy(positionAccuracy),
                                        place.distanceMetres), 0.0);
    }
    if (result.address.isEmpty())
        result.accuracy = Accuracy(AccuracyNone, 0.0, 0.0);
    return result;
}
