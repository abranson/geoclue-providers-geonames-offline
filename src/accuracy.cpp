/*
 * Copyright (C) 2026 Jolla Mobile Ltd
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "accuracy.h"

QDBusArgument &operator<<(QDBusArgument &argument, const Accuracy &accuracy)
{
    argument.beginStructure();
    argument << accuracy.level() << accuracy.horizontal() << accuracy.vertical();
    argument.endStructure();
    return argument;
}

const QDBusArgument &operator>>(const QDBusArgument &argument, Accuracy &accuracy)
{
    int level;
    double horizontal;
    double vertical;
    argument.beginStructure();
    argument >> level >> horizontal >> vertical;
    argument.endStructure();
    accuracy = Accuracy(level, horizontal, vertical);
    return argument;
}
