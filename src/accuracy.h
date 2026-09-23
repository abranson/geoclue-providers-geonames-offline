/*
 * Copyright (C) 2026 Jolla Mobile Ltd
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#ifndef GEOCLUE_GEONAMES_ACCURACY_H
#define GEOCLUE_GEONAMES_ACCURACY_H

#include <QtCore/QMetaType>
#include <QtCore/QMap>
#include <QtCore/QString>
#include <QtDBus/QDBusArgument>

typedef QMap<QString, QString> Address;

class Accuracy
{
public:
    Accuracy(int level = 0, double horizontal = 0.0, double vertical = 0.0)
        : m_level(level), m_horizontal(horizontal), m_vertical(vertical) {}

    int level() const { return m_level; }
    double horizontal() const { return m_horizontal; }
    double vertical() const { return m_vertical; }

private:
    int m_level;
    double m_horizontal;
    double m_vertical;
};

Q_DECLARE_METATYPE(Accuracy)
Q_DECLARE_METATYPE(Address)

QDBusArgument &operator<<(QDBusArgument &argument, const Accuracy &accuracy);
const QDBusArgument &operator>>(const QDBusArgument &argument, Accuracy &accuracy);

#endif
