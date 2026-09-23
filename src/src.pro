TARGET = geoclue-geonames-offline
TEMPLATE = app
CONFIG += console c++11
CONFIG -= app_bundle

QT = core dbus
LIBS += -Wl,--no-as-needed -l:libsqlite3.so.0

target.path = /usr/libexec

session_dbus_service.files = org.freedesktop.Geoclue.Providers.GeonamesOffline.service
session_dbus_service.path = /usr/share/dbus-1/services

geoclue_provider.files = geoclue-geonames-offline.provider
geoclue_provider.path = /usr/share/geoclue-providers

HEADERS += \
    accuracy.h \
    dbusadaptors.h \
    geonamesprovider.h \
    hybrispositionsource.h \
    placedatabase.h \
    positionsource.h \
    sqlite3_compat.h

SOURCES += \
    accuracy.cpp \
    dbusadaptors.cpp \
    geonamesprovider.cpp \
    hybrispositionsource.cpp \
    main.cpp \
    placedatabase.cpp

OTHER_FILES += \
    geoclue-geonames-offline.provider \
    org.freedesktop.Geoclue.Providers.GeonamesOffline.service

INSTALLS += target session_dbus_service geoclue_provider
