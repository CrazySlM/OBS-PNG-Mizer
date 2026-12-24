// SPDX-License-Identifier: GPL-2.0-or-later
#include "store.hpp"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QUuid>
#include <QSet>
namespace mizer {
namespace {
QString qs(const std::string &s){return QString::fromStdString(s);}
std::string str(const QJsonValue &v){ return v.toString().toStdString(); }
QString id(){ return QUuid::createUuid().toString(QUuid::WithoutBraces); }
QJsonObject read(const QString &path){
    QFile f(path);
    if(!f.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(f.readAll()).object();
}
bool write(const QString &path,const QJsonObject &o){
    // QSaveFile записывает временный файл и атомарно заменяет оригинал.
    QSaveFile f(path);
    if(!f.open(QIODevice::WriteOnly)) return false;
    auto bytes=QJsonDocument(o).toJson();
    return f.write(bytes)==bytes.size() && f.commit();
}
double bounded(const QJsonObject &o,const char *key,double def,double lo,double hi){
    return std::clamp(o.value(key).toDouble(def),lo,hi);
}
std::string safeImage(const QJsonValue &v){
    auto n=v.toString();
    return !n.isEmpty() && QFileInfo(n).fileName()==n && !n.contains('\\') &&
           n.endsWith(".png",Qt::CaseInsensitive) ? n.toStdString():std::string{};
}
QJsonObject encode(const Model &m){
    QJsonArray levels;
    for(const auto &l:m.levels){
        QJsonArray idle;
        for(const auto &i:l.idle) idle.append(QJsonObject{{"image",qs(i.image)},{"min",i.minSeconds},{"max",i.maxSeconds},{"duration",i.duration},{"enabled",i.enabled}});
        levels.append(QJsonObject{{"db",l.db},{"image",qs(l.image)},{"idle",idle}});
    }
    QJsonArray emotions;
    for(const auto &em:m.emotions) emotions.append(QJsonObject{{"id",qs(em.id)},{"name",qs(em.name)},{"image",qs(em.image)},{"duration",em.duration}});
    const auto &e=m.effects;
    return {{"schema",3},{"width",m.width},{"height",m.height},{"emotions",emotions},{"name",qs(m.name)},{"audioUuid",qs(m.audioUuid)},{"smooth",m.smooth},{"release",m.release},
        {"hysteresis",m.hysteresis},{"levels",levels},{"effects",QJsonObject{{"breath",e.breath},{"shake",e.shake},
          {"breathPercent",e.breathPercent},{"breathPeriod",e.breathPeriod},{"shakePixels",e.shakePixels},{"shakeHz",e.shakeHz},{"shakeMode",e.shakeMode},{"breathMode",e.breathMode}}}};
}
Model decode(const QString &key,const QJsonObject &o){
    Model m; m.id=key.toStdString(); m.name=o.value("name").toString(key).toStdString(); m.audioUuid=str(o.value("audioUuid"));
    m.width=int(bounded(o,"width",512,minCanvasSize,maxCanvasSize));m.height=int(bounded(o,"height",512,minCanvasSize,maxCanvasSize));
    m.smooth=bounded(o,"smooth",.05,0,2); m.release=bounded(o,"release",.15,0,3); m.hysteresis=bounded(o,"hysteresis",2,0,10);
    m.levels.clear();
    QSet<int> used;
    for(auto v:o.value("levels").toArray()){
        const auto l=v.toObject(); Level level;
        level.db=int(bounded(l,"db",-60,-60,0));
        if(used.contains(level.db)) continue;
        used.insert(level.db); level.image=safeImage(l.value("image"));
        for(auto a:l.value("idle").toArray()){
            const auto x=a.toObject(); Idle i; i.image=safeImage(x.value("image"));
            i.minSeconds=bounded(x,"min",3,.01,86400); i.maxSeconds=bounded(x,"max",7,i.minSeconds,86400);
            i.duration=bounded(x,"duration",.12,.01,86400); i.enabled=x.value("enabled").toBool(true);
            level.idle.push_back(i);
        }
        m.levels.push_back(level);
    }
    if(!used.contains(-60)) m.levels.push_back(Level{});
    std::sort(m.levels.begin(),m.levels.end(),[](auto&a,auto&b){return a.db<b.db;});
    auto e=o.value("effects").toObject();
    m.effects={e.value("breath").toBool(),e.value("shake").toBool(),bounded(e,"breathPercent",1.5,0,5),bounded(e,"breathPeriod",4,1,10),
        bounded(e,"shakePixels",2,0,15),bounded(e,"shakeHz",8,1,30),int(bounded(e,"shakeMode",2,0,2)),int(bounded(e,"breathMode",0,0,2))};
    QSet<QString> emotionIds;
    for(auto v:o.value("emotions").toArray()){
        const auto x=v.toObject();auto emotionKey=x.value("id").toString();
        if(emotionKey.isEmpty() || emotionIds.contains(emotionKey))continue;
        emotionIds.insert(emotionKey);
        Emotion em{emotionKey.toStdString(),str(x.value("name")),safeImage(x.value("image")),bounded(x,"duration",0,0,3600)};
        if(!em.image.empty())m.emotions.push_back(em);
    }
    return m;
}
}
Store::Store(QString root):root_(std::move(root)){QDir().mkpath(root_+"/Models");}
QString Store::directory(const Model &m)const{return root_+"/Models/"+qs(m.id);}
QString Store::imagePath(const Model &m,const std::string &image)const{return directory(m)+"/Images/"+qs(image);}
std::vector<Model> Store::loadAll()const{
    std::vector<Model> out;
    for(auto &d:QDir(root_+"/Models").entryList(QDir::Dirs|QDir::NoDotAndDotDot|QDir::NoSymLinks)){
        auto o=read(root_+"/Models/"+d+"/model.json");
        if(!o.isEmpty()) out.push_back(decode(d,o));
    }
    return out;
}
bool Store::save(const Model &m)const{return QDir().mkpath(directory(m)+"/Images")&&write(directory(m)+"/model.json",encode(m));}
bool Store::saveActive(const std::string &id)const{
    auto settings=read(root_+"/settings.json");settings["active"]=qs(id);return write(root_+"/settings.json",settings);
}
QString Store::language()const{
    const auto settings=read(root_+"/settings.json");
    // Существующие русские модели сохраняют привычный язык после обновления.
    const auto value=settings.value("language").toString(settings.contains("active")?"ru":"auto");
    return value=="ru"||value=="en"?value:QString("auto");
}
bool Store::saveLanguage(const QString &language)const{
    auto settings=read(root_+"/settings.json");settings["language"]=language;return write(root_+"/settings.json",settings);
}
std::string Store::active()const{return str(read(root_+"/settings.json").value("active"));}
Model Store::create(const QString &name)const{Model m; m.id=id().toStdString();m.name=name.toStdString();return m;}
bool Store::duplicate(const Model &from, Model &to,const QString &name)const{
    to=from;to.id=id().toStdString();to.name=name.toStdString();
    if(!save(to)) return false;
    for(auto &f:QDir(directory(from)+"/Images").entryList({"*.png"},QDir::Files|QDir::NoSymLinks))
        if(!QFile::copy(imagePath(from,f.toStdString()),imagePath(to,f.toStdString()))){remove(to);return false;}
    return true;
}
bool Store::remove(const Model &m)const{return QDir(directory(m)).removeRecursively();}
std::string Store::importPng(const Model &m,const QString &path)const{
    QImageReader reader(path,"png");
    if(!reader.canRead() || reader.size().isEmpty() || reader.read().isNull()) return {};
    const auto filename=id()+".png";
    if(!QDir().mkpath(directory(m)+"/Images") || !QFile::copy(path,imagePath(m,filename.toStdString()))) return {};
    return filename.toStdString();
}
}
