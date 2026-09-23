/*
 * Copyright (C) 2026 Jolla Mobile Ltd
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "geonamesprovider.h"
#include "placedatabase.h"
#include "positionsource.h"

#include <QtCore/QFileInfo>
#include <QtCore/QTemporaryFile>
#include <QtDBus/QDBusConnection>
#include <QtDBus/QDBusMessage>
#include <QtDBus/QDBusMetaType>
#include <QtDBus/QDBusPendingCallWatcher>
#include <QtTest/QSignalSpy>
#include <QtTest/QTest>

class FakePositionSource : public PositionSource
{
    Q_OBJECT

public:
    explicit FakePositionSource(QObject *parent = 0)
        : PositionSource(parent), starts(0), stops(0) {}

    void start() Q_DECL_OVERRIDE { ++starts; }
    void stop() Q_DECL_OVERRIDE { ++stops; }

    void publish(int timestamp, double latitude, double longitude, const Accuracy &accuracy)
    {
        emit positionChanged(timestamp, latitude, longitude, accuracy);
    }

    int starts;
    int stops;
};

static QDBusMessage asynchronousCall(const QDBusConnection &connection,
                                     const QDBusMessage &message)
{
    QDBusPendingCallWatcher watcher(connection.asyncCall(message, 5000));
    QSignalSpy finished(&watcher, &QDBusPendingCallWatcher::finished);
    if (!watcher.isFinished())
        finished.wait(6000);
    return watcher.reply();
}

static QDBusMessage methodCall(const QString &service, const QString &path,
                               const QString &interface, const QString &member)
{
    return QDBusMessage::createMethodCall(service, path, interface, member);
}

class ProviderTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void addressIsLazyEmptyThenSignalsResolvedFix();
    void dbusReverseAndDisconnectedClientReleasesAllReferences();
    void corruptDatabaseReportsUnavailableOverDBus();
};

void ProviderTest::initTestCase()
{
    qRegisterMetaType<Address>();
    qRegisterMetaType<Accuracy>();
    qDBusRegisterMetaType<Address>();
    qDBusRegisterMetaType<Accuracy>();
}

void ProviderTest::addressIsLazyEmptyThenSignalsResolvedFix()
{
    const QString path = QString::fromLocal8Bit(qgetenv("GEOCLUE_TEST_DATABASE"));
    QVERIFY(QFileInfo(path).isFile());
    PlaceDatabase database(path);
    QVERIFY(database.isAvailable());
    FakePositionSource source;

    {
        GeonamesProvider provider(&database, &source);
        QSignalSpy changed(&provider, &GeonamesProvider::AddressChanged);
        QVERIFY(changed.isValid());

        Accuracy reverseAccuracy;
        QCOMPARE(provider.PositionToAddress(48.85341, 2.3488, Accuracy(6, 8.0, 0.0),
                                            reverseAccuracy)
                 .value(QStringLiteral("locality")), QStringLiteral("Paris"));
        QCOMPARE(source.starts, 0);

        Address address;
        Accuracy accuracy;
        QCOMPARE(provider.GetAddress(address, accuracy), 0);
        QVERIFY(address.isEmpty());
        QCOMPARE(accuracy.level(), 0);
        QCOMPARE(source.starts, 1);
        provider.GetAddress(address, accuracy);
        QCOMPARE(source.starts, 1);

        source.publish(1234, 48.85341, 2.3488, Accuracy(6, 8.0, 0.0));
        QCOMPARE(changed.count(), 1);
        QCOMPARE(provider.GetAddress(address, accuracy), 1234);
        QCOMPARE(address.value(QStringLiteral("locality")), QStringLiteral("Paris"));
        QCOMPARE(accuracy.level(), 3);
        QVERIFY(accuracy.horizontal() >= 8.0);
    }
    QCOMPARE(source.stops, 1);
}

void ProviderTest::dbusReverseAndDisconnectedClientReleasesAllReferences()
{
    const QString databasePath = QString::fromLocal8Bit(qgetenv("GEOCLUE_TEST_DATABASE"));
    PlaceDatabase database(databasePath);
    QVERIFY(database.isAvailable());
    FakePositionSource source;
    GeonamesProvider provider(&database, &source);

    const QString service = QStringLiteral("org.freedesktop.Geoclue.Providers.GeonamesOffline.Test");
    const QString path = QStringLiteral("/org/freedesktop/Geoclue/Providers/GeonamesOffline/Test");
    QDBusConnection providerBus = QDBusConnection::sessionBus();
    QVERIFY(providerBus.registerObject(path, &provider));
    QVERIFY(providerBus.registerService(service));

    const QString clientName = QStringLiteral("geonames-offline-provider-test-client");
    {
        QDBusConnection client = QDBusConnection::connectToBus(QDBusConnection::SessionBus,
                                                               clientName);
        QVERIFY(client.isConnected());
        QCOMPARE(asynchronousCall(client, methodCall(
                     service, path, QStringLiteral("org.freedesktop.Geoclue"),
                     QStringLiteral("AddReference"))).type(), QDBusMessage::ReplyMessage);
        QCOMPARE(asynchronousCall(client, methodCall(
                     service, path, QStringLiteral("org.freedesktop.Geoclue"),
                     QStringLiteral("AddReference"))).type(), QDBusMessage::ReplyMessage);

        const QDBusMessage emptyAddress = asynchronousCall(client, methodCall(
                    service, path, QStringLiteral("org.freedesktop.Geoclue.Address"),
                    QStringLiteral("GetAddress")));
        QCOMPARE(emptyAddress.type(), QDBusMessage::ReplyMessage);
        QCOMPARE(emptyAddress.arguments().size(), 3);
        QCOMPARE(emptyAddress.arguments().at(0).toInt(), 0);
        QVERIFY(qdbus_cast<Address>(emptyAddress.arguments().at(1)).isEmpty());
        QCOMPARE(qdbus_cast<Accuracy>(emptyAddress.arguments().at(2)).level(), 0);
        QCOMPARE(source.starts, 1);

        QDBusMessage reverse = methodCall(
                    service, path, QStringLiteral("org.freedesktop.Geoclue.ReverseGeocode"),
                    QStringLiteral("PositionToAddress"));
        reverse << 48.85341 << 2.3488 << QVariant::fromValue(Accuracy(6, 12.0, 0.0));
        const QDBusMessage reverseReply = asynchronousCall(client, reverse);
        QCOMPARE(reverseReply.type(), QDBusMessage::ReplyMessage);
        QCOMPARE(reverseReply.arguments().size(), 2);
        QCOMPARE(qdbus_cast<Address>(reverseReply.arguments().at(0))
                 .value(QStringLiteral("locality")), QStringLiteral("Paris"));
        QCOMPARE(qdbus_cast<Accuracy>(reverseReply.arguments().at(1)).level(), 3);

        reverse = methodCall(
                    service, path, QStringLiteral("org.freedesktop.Geoclue.ReverseGeocode"),
                    QStringLiteral("PositionToAddress"));
        reverse << 91.0 << 0.0 << QVariant::fromValue(Accuracy());
        const QDBusMessage invalidReply = asynchronousCall(client, reverse);
        QCOMPARE(invalidReply.type(), QDBusMessage::ErrorMessage);
        QCOMPARE(invalidReply.errorName(), QStringLiteral("org.freedesktop.DBus.Error.InvalidArgs"));
    }
    QDBusConnection::disconnectFromBus(clientName);
    QTRY_COMPARE(source.stops, 1);

    providerBus.unregisterService(service);
    providerBus.unregisterObject(path);
}

void ProviderTest::corruptDatabaseReportsUnavailableOverDBus()
{
    QTemporaryFile corrupt;
    QVERIFY(corrupt.open());
    QCOMPARE(corrupt.write("not sqlite", 10), qint64(10));
    corrupt.flush();
    PlaceDatabase database(corrupt.fileName());
    FakePositionSource source;
    GeonamesProvider provider(&database, &source);
    QCOMPARE(provider.GetStatus(), int(GeonamesProvider::StatusUnavailable));
    Address address;
    Accuracy accuracy;
    QCOMPARE(provider.GetAddress(address, accuracy), 0);
    QVERIFY(address.isEmpty());
    QCOMPARE(source.starts, 0);

    const QString service = QStringLiteral(
                "org.freedesktop.Geoclue.Providers.GeonamesOffline.CorruptTest");
    const QString path = QStringLiteral(
                "/org/freedesktop/Geoclue/Providers/GeonamesOffline/CorruptTest");
    QDBusConnection providerBus = QDBusConnection::sessionBus();
    QVERIFY(providerBus.registerObject(path, &provider));
    QVERIFY(providerBus.registerService(service));

    const QString clientName = QStringLiteral("geonames-offline-corrupt-test-client");
    {
        QDBusConnection client = QDBusConnection::connectToBus(QDBusConnection::SessionBus,
                                                               clientName);
        const QDBusMessage status = asynchronousCall(client, methodCall(
                    service, path, QStringLiteral("org.freedesktop.Geoclue"),
                    QStringLiteral("GetStatus")));
        QCOMPARE(status.type(), QDBusMessage::ReplyMessage);
        QCOMPARE(status.arguments().at(0).toInt(), int(GeonamesProvider::StatusUnavailable));

        QDBusMessage reverse = methodCall(
                    service, path, QStringLiteral("org.freedesktop.Geoclue.ReverseGeocode"),
                    QStringLiteral("PositionToAddress"));
        reverse << 48.85341 << 2.3488 << QVariant::fromValue(Accuracy(6, 10.0, 0.0));
        const QDBusMessage unavailable = asynchronousCall(client, reverse);
        QCOMPARE(unavailable.type(), QDBusMessage::ErrorMessage);
        QCOMPARE(unavailable.errorName(),
                 QStringLiteral("org.freedesktop.Geoclue.Error.NotAvailable"));
    }
    QDBusConnection::disconnectFromBus(clientName);
    providerBus.unregisterService(service);
    providerBus.unregisterObject(path);
}

QTEST_MAIN(ProviderTest)
#include "tst_provider.moc"
