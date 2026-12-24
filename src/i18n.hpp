// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QString>
namespace mizer {
// Выбор языка действует на один запуск OBS. Пользовательские названия не переводятся.
inline bool englishUi=false;
inline void configureLanguage(const QString &choice,const QString &obsLocale){
    englishUi=choice=="en"||(choice=="auto"&&!obsLocale.startsWith("ru",Qt::CaseInsensitive));
}
inline QString T(const char *ru,const char *en){return QString::fromUtf8(englishUi?en:ru);}
}
