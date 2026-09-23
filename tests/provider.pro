TARGET = tst_provider
TEMPLATE = app
CONFIG += console testcase c++11
CONFIG -= app_bundle

QT = core dbus testlib
LIBS += -Wl,--no-as-needed -l:libsqlite3.so.0

INCLUDEPATH += ../src

HEADERS += \
    ../src/accuracy.h \
    ../src/dbusadaptors.h \
    ../src/geonamesprovider.h \
    ../src/placedatabase.h \
    ../src/positionsource.h \
    ../src/sqlite3_compat.h

SOURCES += \
    tst_provider.cpp \
    ../src/accuracy.cpp \
    ../src/dbusadaptors.cpp \
    ../src/geonamesprovider.cpp \
    ../src/placedatabase.cpp
