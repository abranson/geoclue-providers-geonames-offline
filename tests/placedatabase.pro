TARGET = tst_placedatabase
TEMPLATE = app
CONFIG += console testcase c++11
CONFIG -= app_bundle

QT = core dbus testlib
LIBS += -Wl,--no-as-needed -l:libsqlite3.so.0

INCLUDEPATH += ../src

HEADERS += \
    ../src/accuracy.h \
    ../src/placedatabase.h \
    ../src/sqlite3_compat.h

SOURCES += \
    tst_placedatabase.cpp \
    ../src/accuracy.cpp \
    ../src/placedatabase.cpp
