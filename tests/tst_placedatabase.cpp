/*
 * Copyright (C) 2026 Jolla Mobile Ltd
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "placedatabase.h"
#include "sqlite3_compat.h"

#include <QtCore/QFileInfo>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTemporaryFile>
#include <QtTest/QTest>

class PlaceDatabaseTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void knownLocations_data();
    void knownLocations();
    void openOceanIsEmpty();
    void thresholdsTiesAndAntimeridian();
    void invalidCoordinatesAreRejected_data();
    void invalidCoordinatesAreRejected();
    void missingAndCorruptDatabasesAreUnavailable();

private:
    QScopedPointer<PlaceDatabase> m_database;
};

void PlaceDatabaseTest::initTestCase()
{
    const QString path = QString::fromLocal8Bit(qgetenv("GEOCLUE_TEST_DATABASE"));
    QVERIFY2(QFileInfo(path).isFile(), "GEOCLUE_TEST_DATABASE must name the generated database");
    m_database.reset(new PlaceDatabase(path));
    QVERIFY2(m_database->isAvailable(), qPrintable(m_database->errorString()));
}

void PlaceDatabaseTest::knownLocations_data()
{
    QTest::addColumn<double>("latitude");
    QTest::addColumn<double>("longitude");
    QTest::addColumn<QString>("countryCode");
    QTest::addColumn<QString>("locality");

    QTest::newRow("Paris") << 48.85341 << 2.3488 << QStringLiteral("FR") << QStringLiteral("Paris");
    QTest::newRow("Helsinki") << 60.1699 << 24.9384 << QStringLiteral("FI") << QStringLiteral("Helsinki");
    QTest::newRow("Tokyo") << 35.6895 << 139.69171 << QStringLiteral("JP") << QStringLiteral("Tokyo");
    QTest::newRow("Basel border") << 47.5596 << 7.5886 << QStringLiteral("CH") << QStringLiteral("Basel");
    QTest::newRow("small island") << 60.0973 << 19.9348 << QStringLiteral("AX") << QStringLiteral("Mariehamn");
}

void PlaceDatabaseTest::knownLocations()
{
    QFETCH(double, latitude);
    QFETCH(double, longitude);
    QFETCH(QString, countryCode);
    QFETCH(QString, locality);
    const PlaceDatabase::Result result = m_database->lookup(
                latitude, longitude, Accuracy(6, 12.0, 0.0));
    QCOMPARE(result.address.value(QStringLiteral("countrycode")), countryCode);
    QCOMPARE(result.address.value(QStringLiteral("locality")), locality);
    QCOMPARE(result.accuracy.level(), 3);
    QVERIFY(result.accuracy.horizontal() >= 12.0);
}

void PlaceDatabaseTest::openOceanIsEmpty()
{
    const PlaceDatabase::Result result = m_database->lookup(0.0, -140.0, Accuracy());
    QVERIFY(result.address.isEmpty());
    QCOMPARE(result.accuracy.level(), 0);
}

void PlaceDatabaseTest::thresholdsTiesAndAntimeridian()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.path() + QStringLiteral("/fixture.sqlite");
    sqlite3 *database = 0;
    QCOMPARE(sqlite3_open(path.toLocal8Bit().constData(), &database), SQLITE_OK);
    const char schema[] =
            "CREATE TABLE metadata(key TEXT PRIMARY KEY,value TEXT NOT NULL) WITHOUT ROWID;"
            "INSERT INTO metadata VALUES('schema_version','1');"
            "CREATE TABLE countries(id INTEGER PRIMARY KEY,code TEXT UNIQUE,name TEXT);"
            "INSERT INTO countries VALUES(1,'AA','Alpha');"
            "INSERT INTO countries VALUES(2,'BB','Beta');"
            "CREATE TABLE admin1(code TEXT PRIMARY KEY,name TEXT) WITHOUT ROWID;"
            "CREATE TABLE admin2(code TEXT PRIMARY KEY,name TEXT) WITHOUT ROWID;"
            "CREATE TABLE places(id INTEGER PRIMARY KEY,name TEXT,latitude REAL,longitude REAL,"
            "country_code TEXT,admin1_code TEXT,admin2_code TEXT,population INTEGER);"
            "CREATE VIRTUAL TABLE place_rtree USING rtree(id,min_latitude,max_latitude,"
            "min_longitude,max_longitude);"
            "INSERT INTO places VALUES(100,'Small',0,0.1,'AA','','',500);"
            "INSERT INTO places VALUES(60,'Large Later',0,-0.1,'AA','','',1000);"
            "INSERT INTO places VALUES(50,'Large Winner',0.1,0,'AA','','',1000);"
            "INSERT INTO places VALUES(200,'Dateline',0,-179.95,'BB','','',500);"
            "INSERT INTO place_rtree VALUES(100,0,0,0.1,0.1);"
            "INSERT INTO place_rtree VALUES(60,0,0,-0.1,-0.1);"
            "INSERT INTO place_rtree VALUES(50,0.1,0.1,0,0);"
            "INSERT INTO place_rtree VALUES(200,0,0,-179.95,-179.95);"
            "CREATE TABLE country_parts(id INTEGER PRIMARY KEY,country_id INTEGER,polygon_json TEXT);"
            "CREATE VIRTUAL TABLE country_rtree USING rtree(id,min_latitude,max_latitude,"
            "min_longitude,max_longitude);"
            "INSERT INTO country_parts VALUES(1,1,'[[[-2,-2],[2,-2],[2,2],[-2,2],[-2,-2]]]');"
            "INSERT INTO country_parts VALUES(2,2,'[[[179,-1],[181,-1],[181,1],[179,1],[179,-1]]]');"
            "INSERT INTO country_rtree VALUES(1,-2,2,-2,2);"
            "INSERT INTO country_rtree VALUES(2,-1,1,179,181);";
    char *error = 0;
    const int result = sqlite3_exec(database, schema, 0, 0, &error);
    const QByteArray errorText = error ? QByteArray(error) : QByteArray();
    sqlite3_free(error);
    sqlite3_close(database);
    QCOMPARE(result, SQLITE_OK);
    QVERIFY2(errorText.isEmpty(), errorText.constData());

    PlaceDatabase fixture(path);
    QVERIFY2(fixture.isAvailable(), qPrintable(fixture.errorString()));
    QCOMPARE(fixture.lookup(0.0, 0.0, Accuracy()).address.value(QStringLiteral("locality")),
             QStringLiteral("Large Winner"));

    const PlaceDatabase::Result land = fixture.lookup(0.0, 1.5, Accuracy());
    QCOMPARE(land.address.value(QStringLiteral("countrycode")), QStringLiteral("AA"));
    QVERIFY(!land.address.contains(QStringLiteral("locality")));

    QVERIFY(fixture.lookup(0.0, 3.0, Accuracy()).address.isEmpty());

    const PlaceDatabase::Result dateline = fixture.lookup(0.0, 179.9, Accuracy());
    QCOMPARE(dateline.address.value(QStringLiteral("countrycode")), QStringLiteral("BB"));
    QCOMPARE(dateline.address.value(QStringLiteral("locality")), QStringLiteral("Dateline"));
}

void PlaceDatabaseTest::invalidCoordinatesAreRejected_data()
{
    QTest::addColumn<double>("latitude");
    QTest::addColumn<double>("longitude");
    QTest::newRow("north") << 91.0 << 0.0;
    QTest::newRow("south") << -91.0 << 0.0;
    QTest::newRow("east") << 0.0 << 181.0;
    QTest::newRow("west") << 0.0 << -181.0;
    QTest::newRow("nan") << qQNaN() << 0.0;
    QTest::newRow("infinity") << 0.0 << qInf();
}

void PlaceDatabaseTest::invalidCoordinatesAreRejected()
{
    QFETCH(double, latitude);
    QFETCH(double, longitude);
    QVERIFY(!PlaceDatabase::validCoordinates(latitude, longitude));
    QVERIFY(m_database->lookup(latitude, longitude, Accuracy()).address.isEmpty());
}

void PlaceDatabaseTest::missingAndCorruptDatabasesAreUnavailable()
{
    PlaceDatabase missing(QStringLiteral("/definitely/missing/geonames.sqlite"));
    QVERIFY(!missing.isAvailable());

    QTemporaryFile corrupt;
    QVERIFY(corrupt.open());
    QCOMPARE(corrupt.write("not sqlite", 10), qint64(10));
    corrupt.flush();
    PlaceDatabase invalid(corrupt.fileName());
    QVERIFY(!invalid.isAvailable());
}

QTEST_MAIN(PlaceDatabaseTest)
#include "tst_placedatabase.moc"
