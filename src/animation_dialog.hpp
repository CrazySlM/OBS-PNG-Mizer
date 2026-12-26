// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "store.hpp"
#include <optional>
class QWidget;
namespace mizer {
// Возвращает последовательность только после подтверждения. Отмена не изменяет модель.
std::optional<Animation> editAnimation(QWidget *parent,const Store &store,const Model &model,const Animation &initial,const std::string &base,bool objects=false,const Layer *layer=nullptr,int db=-60,const std::string &emotion={});
}

