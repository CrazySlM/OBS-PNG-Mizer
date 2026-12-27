// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QJsonArray>
#include <QString>
namespace mizer {
struct UpdateResult {
    QJsonArray releases;
    QString error;
    bool stableOnly=false;
};
UpdateResult fetchReleases(bool stableOnly=false);
}
