/*
 * Copyright (C) 2026 Jolla Mobile Ltd
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#ifndef GEOCLUE_GEONAMES_POSITIONSOURCE_H
#define GEOCLUE_GEONAMES_POSITIONSOURCE_H

#include "accuracy.h"

#include <QtCore/QObject>

class PositionSource : public QObject
{
    Q_OBJECT

public:
    explicit PositionSource(QObject *parent = 0) : QObject(parent) {}
    virtual ~PositionSource() {}

    virtual void start() = 0;
    virtual void stop() = 0;

signals:
    void positionChanged(int timestamp, double latitude, double longitude,
                         const Accuracy &accuracy);
};

#endif
