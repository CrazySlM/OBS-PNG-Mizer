// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QVersionNumber>
namespace mizer {
struct ReleaseTag {
    QString tag;
    QVersionNumber version;
    QString suffix;
    static ReleaseTag parse(const QString &s){
        static const QRegularExpression pattern(R"(^v?([0-9]{1,8}\.[0-9]{1,8}\.[0-9]{1,8})(?:-([A-Za-z0-9.-]{1,64}))?\z)");
        auto match=pattern.match(s);
        if(!match.hasMatch())return {};
        return {s,QVersionNumber::fromString(match.captured(1)),match.captured(2)};
    }
    bool newer(const ReleaseTag &other)const{
        int diff=QVersionNumber::compare(version,other.version);
        if(diff)return diff>0;
        if(suffix.isEmpty()!=other.suffix.isEmpty())return suffix.isEmpty();
        // GitHub returns recent releases first. Keep the first preview of a given version.
        return false;
    }
};
inline QString updateTag(const QJsonArray &list,bool previews,const QString &installed){
    auto best=ReleaseTag::parse(installed);
    QString result;
    for(const auto &entry:list){
        const auto object=entry.toObject();
        if(object.value("draft").toBool(true))continue;
        auto tag=ReleaseTag::parse(object.value("tag_name").toString());
        if(tag.tag.isEmpty()||(!previews&&(object.value("prerelease").toBool(true)||!tag.suffix.isEmpty())))continue;
        if(tag.newer(best)){best=tag;result=tag.tag;}
    }
    return result;
}
inline bool updateDue(qint64 now,qint64 last){
    return last<=0||last>now||now-last>=86400;
}
}
