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
#include <QDataStream>
#include <QRegularExpression>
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
    // Имена генерируются как UUID; запрещаем пути, ADS и специальные имена Windows.
    static const QRegularExpression allowed("^[A-Za-z0-9_-]{1,100}\\.png$",QRegularExpression::CaseInsensitiveOption);
    if(!allowed.match(n).hasMatch())return {};
    const auto base=n.left(n.size()-4).toUpper();
    static const QRegularExpression reserved("^(CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])$");
    return reserved.match(base).hasMatch()?std::string{}:n.toStdString();
}
QJsonArray encodeAnimation(const Animation &clip){
    QJsonArray a;for(const auto &f:clip){
        QJsonArray objects;
        for(const auto &v:f.objects)objects.append(QJsonObject{{"image",qs(v.image)},{"x",v.x},{"y",v.y},{"scale",v.scale},{"angle",v.angle},{"opacity",v.opacity}});
        a.append(QJsonObject{{"image",qs(f.image)},{"seconds",f.seconds},{"dx",f.offset.x},{"dy",f.offset.y},{"zoom",f.offset.scale},{"rotation",f.offset.angle},{"objects",objects}});
    }
    return a;
}
Animation decodeAnimation(const QJsonValue &value){
    Animation a;
    for(auto v:value.toArray()){
        if(a.size()>=maxAnimationFrames)break;
        const auto o=v.toObject();auto image=safeImage(o.value("image"));
        if(image.empty())continue;
        AnimationFrame f{std::move(image),bounded(o,"seconds",.12,minFrameSeconds,maxFrameSeconds)};
        f.offset={bounded(o,"dx",0,-8192,8192),bounded(o,"dy",0,-8192,8192),bounded(o,"zoom",1,.01,10),bounded(o,"rotation",0,-360,360)};
        for(const auto &entry:o.value("objects").toArray()){
            if(f.objects.size()>=16)break;
            const auto v=entry.toObject();auto file=safeImage(v.value("image"));
            if(!file.empty())f.objects.push_back({file,bounded(v,"x",0,-8192,8192),bounded(v,"y",0,-8192,8192),
                bounded(v,"scale",1,.01,10),bounded(v,"angle",0,-360,360),int(bounded(v,"opacity",100,0,100))});
        }
        a.push_back(std::move(f));
    }
    return a;
}
QJsonObject encodeProfile(const VoiceProfile &m){
    QJsonArray levels;
    for(const auto &l:m.levels){
        QJsonArray idle;
        for(const auto &i:l.idle) idle.append(QJsonObject{{"automatic",i.automatic},{"button",i.button},{"interrupt",i.interrupt},{"keepBase",i.keepBase},{"image",qs(i.image)},{"min",i.minSeconds},{"max",i.maxSeconds},{"duration",i.duration},{"enabled",i.enabled},{"chance",i.chance},{"name",qs(i.name)},{"independent",i.independent},{"animation",encodeAnimation(i.animation)}});
        QJsonArray variations;for(const auto &v:l.variations)variations.append(qs(v));
        levels.append(QJsonObject{{"variations",variations},{"label",qs(l.label)},{"db",l.db},{"image",qs(l.image)},{"idle",idle},{"ownIdle",l.ownIdle},{"groupMin",l.groupMin},{"groupMax",l.groupMax},{"animation",encodeAnimation(l.animation)}});
    }
    const auto &e=m.effects;
    return {{"smooth",m.smooth},{"release",m.release},{"hysteresis",m.hysteresis},{"levels",levels},{"effects",QJsonObject{{"breath",e.breath},{"shake",e.shake},
          {"breathPercent",e.breathPercent},{"breathPeriod",e.breathPeriod},{"shakePixels",e.shakePixels},{"shakeHz",e.shakeHz},{"shakeMode",e.shakeMode},{"breathMode",e.breathMode},{"breathAngle",e.breathAngle}}}};
}
QJsonObject encode(const Model &m,bool ignoreQuickAccess=false){
    auto result=encodeProfile(m);
    result["schema"]=13;
    QJsonObject looks;
    for(auto &[name,ids]:m.looks){
        QJsonArray list;for(auto &key:ids)list.append(qs(key));looks[qs(name)]=list;
    }
    result["looks"]=looks;
    result["variationMode"]=m.variationMode;
    result["variationMs"]=m.variationMs;
    result["width"]=m.width;result["height"]=m.height;result["name"]=qs(m.name);result["audioUuid"]=qs(m.audioUuid);
    QJsonArray subs;
    for(const auto &sub:m.submodels){
        auto o=encodeProfile(sub);o["id"]=qs(sub.id);o["name"]=qs(sub.name);o["defaultImage"]=qs(sub.defaultImage);
        o["inheritMarkers"]=sub.inheritMarkers;o["overrides"]=int(sub.overrides);
        subs.append(o);
    }
    result["submodels"]=subs;
    QJsonArray layers;
    for(const auto &l:m.layers){
        QJsonArray markers,poses,events;
        for(int db:l.markers)markers.append(db);
        for(const auto &[db,p]:l.poses)poses.append(QJsonObject{{"db",db},{"x",p.x},{"y",p.y},{"scale",p.scale},{"angle",p.angle}});
        for(const auto &e:l.events)events.append(QJsonObject{
            {"image",qs(e.image)},{"animation",encodeAnimation(e.animation)},{"enabled",e.enabled},
            {"min",e.minSeconds},{"max",e.maxSeconds},{"duration",e.duration},{"chance",e.chance},
            {"reveal",e.reveal},{"keep",e.keep},{"name",qs(e.name)},{"automatic",e.automatic},{"button",e.button}});
        QJsonObject contexts;
        auto encodePose=[](const Pose &p){return QJsonObject{{"x",p.x},{"y",p.y},{"scale",p.scale},{"angle",p.angle}};};
        for(const auto &[id,c]:l.contexts){
            QJsonObject item,poseMap,visibleMap;
            if(c.allPose)item["allPose"]=encodePose(*c.allPose);
            if(c.allVisible.has_value())item["allVisible"]=*c.allVisible;
            for(const auto &[db,p]:c.poses)poseMap[QString::number(db)]=encodePose(p);
            for(const auto &[db,v]:c.visibility)visibleMap[QString::number(db)]=v;
            if(!poseMap.isEmpty())item["poses"]=poseMap;
            if(!visibleMap.isEmpty())item["visibility"]=visibleMap;
            if(!item.isEmpty())contexts[qs(id)]=item;
        }
        QJsonObject anchors;
        for(auto &[key,p]:l.anchors)anchors[qs(key)]=QJsonObject{{"x",p.x},{"y",p.y},{"angle",p.angle},{"scale",p.scale}};
        layers.append(QJsonObject{{"group",qs(l.group)},{"exclusive",l.exclusive},{"locked",l.locked},
            {"followHidden",l.followHidden},{"anchors",anchors},{"part",l.part},{"parent",qs(l.parent)},{"pivotX",l.pivotX},{"pivotY",l.pivotY},{"restricted",l.restricted},{"markers",markers},{"poses",poses},{"contexts",contexts},{"events",events},
            {"followShake",l.followShake},{"followBreath",l.followBreath},{"followSway",l.followSway},
            {"id",qs(l.id)},{"name",qs(l.name)},{"image",qs(l.image)},{"animation",encodeAnimation(l.animation)},{"x",l.x},{"y",l.y},{"scale",l.scale},{"angle",l.angle},{"behind",l.behind},{"enabled",l.enabled},{"quickAccess",!ignoreQuickAccess&&l.quickAccess},{"trigger",int(l.trigger)},{"emotionId",qs(l.emotionId)},{"minDb",l.minDb},{"maxDb",l.maxDb}});
    }
    result["layers"]=layers;return result;
}
void decodeProfile(VoiceProfile &m,const QJsonObject &o,int schema){
    m.smooth=bounded(o,"smooth",.05,0,2);m.release=bounded(o,"release",.15,0,3);m.hysteresis=bounded(o,"hysteresis",2,0,10);
    m.levels.clear();
    QSet<int> used;
    for(auto v:o.value("levels").toArray()){
        const auto l=v.toObject(); Level level;
        level.label=l.value("label").toString().trimmed().left(64).toStdString();
        level.db=int(bounded(l,"db",-60,-60,0));
        if(used.contains(level.db)) continue;
        used.insert(level.db); level.image=safeImage(l.value("image"));level.ownIdle=l.value("ownIdle").toBool(false);
        level.animation=decodeAnimation(l.value("animation"));
        if(!level.animation.empty())level.image=level.animation.front().image;
        if(schema>=8&&!level.image.empty())for(const auto &v:l.value("variations").toArray()){
            if(level.variations.size()>=maxVoiceVariations-1)break;
            const auto file=safeImage(v);
            if(!file.empty()&&file!=level.image&&std::find(level.variations.begin(),level.variations.end(),file)==level.variations.end())level.variations.push_back(file);
        }
        level.groupMin=bounded(l,"groupMin",3,.01,86400);
        level.groupMax=bounded(l,"groupMax",7,level.groupMin,86400);
        for(auto a:l.value("idle").toArray()){
            const auto x=a.toObject(); Idle i; i.image=safeImage(x.value("image"));
            i.minSeconds=bounded(x,"min",3,.01,86400); i.maxSeconds=bounded(x,"max",7,i.minSeconds,86400);
            i.duration=bounded(x,"duration",.12,.01,86400); i.enabled=x.value("enabled").toBool(true);i.chance=int(bounded(x,"chance",100,0,100));
            i.name=x.value("name").toString().trimmed().left(100).toStdString();
            i.automatic=x.value("automatic").toBool(true);i.button=x.value("button").toBool(true);
            i.interrupt=x.value("interrupt").toBool(true);i.keepBase=x.value("keepBase").toBool(false);
            i.independent=schema>=6?x.value("independent").toBool(false):!l.value("randomIdle").toBool(false);
            i.animation=decodeAnimation(x.value("animation"));if(!i.animation.empty())i.image=i.animation.front().image;
            level.idle.push_back(std::move(i));
        }
        m.levels.push_back(level);
    }
    if(!used.contains(-60)) m.levels.push_back(Level{});
    std::sort(m.levels.begin(),m.levels.end(),[](auto&a,auto&b){return a.db<b.db;});
    auto e=o.value("effects").toObject();
    m.effects={e.value("breath").toBool(),e.value("shake").toBool(),bounded(e,"breathPercent",1.5,0,5),bounded(e,"breathPeriod",4,1,10),
        bounded(e,"shakePixels",2,0,15),bounded(e,"shakeHz",8,1,30),int(bounded(e,"shakeMode",2,0,2)),int(bounded(e,"breathMode",0,0,2)),bounded(e,"breathAngle",0,0,5)};
}
Model decode(const QString &key,const QJsonObject &o){
    Model m; m.id=key.toStdString();m.name=o.value("name").toString(key).toStdString();m.audioUuid=str(o.value("audioUuid"));
    m.width=int(bounded(o,"width",512,minCanvasSize,maxCanvasSize));m.height=int(bounded(o,"height",512,minCanvasSize,maxCanvasSize));
    const int schema=o.value("schema").toInt(4);
    const auto looks=o.value("looks").toObject();
    for(auto it=looks.begin();it!=looks.end();++it){
        auto &ids=m.looks[it.key().toStdString()];
        for(auto v:it.value().toArray())ids.insert(str(v));
    }
    if(schema>=9){
        const int mode=o.value("variationMode").toInt(-1);
        if(mode>=0&&mode<=2)m.variationMode=mode;
        int ms=o.value("variationMs").toInt();
        if(ms>0)m.variationMs=std::clamp(ms,minVariationMs,maxVariationMs);
    }
    decodeProfile(m,o,schema);
    QSet<QString> used;
    for(const auto &v:o.value("submodels").toArray()){
        const auto x=v.toObject();const auto key=x.value("id").toString();
        if(key.isEmpty()||used.contains(key))continue;used.insert(key);
        Submodel sub;sub.id=key.toStdString();sub.name=str(x.value("name"));sub.defaultImage=safeImage(x.value("defaultImage"));
        sub.inheritMarkers=x.value("inheritMarkers").toBool(true);
        // Старые отключённые группы сохраняют все свои значения; включённые наследуют каждое поле.
        if(o.value("schema").toInt()>=5)sub.overrides=uint32_t(x.value("overrides").toInt())&AllOverrides;
        else {
            if(!x.value("inheritVoice").toBool(true))sub.overrides|=VoiceMask;
            if(!x.value("inheritBreath").toBool(true))sub.overrides|=BreathMask;
            if(!x.value("inheritShake").toBool(true))sub.overrides|=ShakeMask;
        }
        decodeProfile(sub,x,schema);syncMarkers(m,sub);m.submodels.push_back(std::move(sub));
    }
    // Schema 3: прежние эмоции превращаем в субмодели с резервным PNG.
    for(const auto &v:o.value("emotions").toArray()){
        const auto x=v.toObject();const auto key=x.value("id").toString();
        auto file=safeImage(x.value("image"));if(key.isEmpty()||used.contains(key)||file.empty())continue;used.insert(key);
        Submodel sub;sub.id=key.toStdString();sub.name=str(x.value("name"));sub.defaultImage=std::move(file);
        syncMarkers(m,sub);m.submodels.push_back(std::move(sub));
    }
    used.clear();
    for(const auto &v:o.value("layers").toArray()){
        const auto x=v.toObject();const auto key=x.value("id").toString();
        static const QRegularExpression valid("^[A-Za-z0-9_-]{1,100}$");
        if(!valid.match(key).hasMatch()||used.contains(key))continue;
        used.insert(key);Layer l;l.id=key.toStdString();l.name=x.value("name").toString().left(100).toStdString();
        l.group=x.value("group").toString().trimmed().left(80).toStdString();
        l.exclusive=x.value("exclusive").toBool();l.locked=x.value("locked").toBool();l.followHidden=x.value("followHidden").toBool();
        const auto anchors=x.value("anchors").toObject();
        for(auto it=anchors.begin();it!=anchors.end();++it){
            auto p=it.value().toObject();
            l.anchors[it.key().toStdString()]={bounded(p,"x",0,-8192,8192),bounded(p,"y",0,-8192,8192),bounded(p,"scale",1,.01,4),bounded(p,"angle",0,-360,360)};
        }
        l.part=x.value("part").toBool();l.parent=str(x.value("parent"));
        l.pivotX=bounded(x,"pivotX",0,-8192,8192);l.pivotY=bounded(x,"pivotY",0,-8192,8192);
        l.image=safeImage(x.value("image"));l.animation=decodeAnimation(x.value("animation"));if(!l.animation.empty())l.image=l.animation.front().image;
        l.x=bounded(x,"x",0,-8192,8192);l.y=bounded(x,"y",0,-8192,8192);l.scale=bounded(x,"scale",1,.01,4);l.angle=bounded(x,"angle",0,-180,180);
        l.behind=x.value("behind").toBool();l.enabled=x.value("enabled").toBool();
        l.quickAccess=x.value("quickAccess").toBool(false);
        if(schema>=8){
            l.trigger=LayerTrigger(int(bounded(x,"trigger",0,0,3)));
            l.emotionId=str(x.value("emotionId"));
            l.minDb=int(bounded(x,"minDb",-60,-60,0));l.maxDb=int(bounded(x,"maxDb",0,l.minDb,0));
            l.maxDb=std::max(l.minDb,l.maxDb);
        }
        if(schema>=9){
            l.followShake=x.value("followShake").toBool(true);
            l.followBreath=x.value("followBreath").toBool(true);
            l.followSway=x.value("followSway").toBool(true);
            l.restricted=x.value("restricted").toBool();
            for(auto d:x.value("markers").toArray()){
                int db=d.toInt(1);if(db>=-60&&db<=0)l.markers.insert(db);
            }
            for(auto v:x.value("poses").toArray()){
                auto p=v.toObject();int db=p.value("db").toInt(1);
                if(db>=-60&&db<=0)l.poses[db]={bounded(p,"x",l.x,-8192,8192),bounded(p,"y",l.y,-8192,8192),
                    bounded(p,"scale",l.scale,.01,4),bounded(p,"angle",l.angle,-180,180)};
            }
            for(auto v:x.value("events").toArray()){
                const auto a=v.toObject();LayerIdle e;
                e.animation=decodeAnimation(a.value("animation"));
                e.image=e.animation.empty()?safeImage(a.value("image")):e.animation.front().image;
                if(e.image.empty())continue;
                e.enabled=a.value("enabled").toBool(true);e.reveal=a.value("reveal").toBool();
                e.keep=a.value("keep").toBool(true);e.name=a.value("name").toString().left(100).toStdString();e.automatic=a.value("automatic").toBool(true);e.button=a.value("button").toBool(true);e.chance=int(bounded(a,"chance",100,0,100));
                e.minSeconds=bounded(a,"min",3,.01,86400);e.maxSeconds=bounded(a,"max",7,e.minSeconds,86400);
                e.duration=bounded(a,"duration",.12,.01,86400);
                l.events.push_back(std::move(e));
            }
        }
        if(schema>=13){
            auto decodePose=[&](QJsonObject p){return Pose{bounded(p,"x",l.x,-8192,8192),bounded(p,"y",l.y,-8192,8192),bounded(p,"scale",l.scale,.01,4),bounded(p,"angle",l.angle,-180,180)};};
            const auto context=x.value("contexts").toObject();
            for(auto it=context.begin();it!=context.end();++it){
                const auto id=it.key().toStdString();
                if(!id.empty()&&std::none_of(m.submodels.begin(),m.submodels.end(),[&](const auto &sub){return sub.id==id;}))continue;
                const auto value=it.value().toObject();LayerContext c;
                if(!id.empty()&&value.value("allPose").isObject())c.allPose=decodePose(value.value("allPose").toObject());
                if(value.value("allVisible").isBool())c.allVisible=value.value("allVisible").toBool();
                const auto poses=value.value("poses").toObject();
                for(auto p=poses.begin();p!=poses.end();++p){
                    bool ok=false;const int db=p.key().toInt(&ok);
                    if(ok&&db>=-60&&db<=0&&!id.empty()&&p.value().isObject())c.poses[db]=decodePose(p.value().toObject());
                }
                const auto visibility=value.value("visibility").toObject();
                for(auto v=visibility.begin();v!=visibility.end();++v){
                    bool ok=false;const int db=v.key().toInt(&ok);
                    if(ok&&db>=-60&&db<=0&&v.value().isBool())c.visibility[db]=v.value().toBool();
                }
                if(c.allPose||c.allVisible.has_value()||!c.poses.empty()||!c.visibility.empty())l.contexts.emplace(id,std::move(c));
            }
        }
        m.layers.push_back(std::move(l));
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
bool Store::equivalent(const Model &a,const Model &b,bool ignoreQuickAccess)const{return a.id==b.id&&encode(a,ignoreQuickAccess)==encode(b,ignoreQuickAccess);}
std::string Store::defaultAudio()const{return str(read(root_+"/settings.json").value("defaultAudio"));}
bool Store::saveDefaultAudio(const std::string &uuid)const{
    auto settings=read(root_+"/settings.json");settings["defaultAudio"]=qs(uuid);return write(root_+"/settings.json",settings);
}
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
bool Store::dockBlockVisible(const QString &key)const{return read(root_+"/settings.json").value(key).toBool(true);}
bool Store::saveDockBlock(const QString &key,bool visible)const{
    auto settings=read(root_+"/settings.json");settings[key]=visible;return write(root_+"/settings.json",settings);
}
std::string Store::active()const{return str(read(root_+"/settings.json").value("active"));}
Model Store::create(const QString &name)const{Model m; m.id=id().toStdString();m.name=name.toStdString();m.audioUuid=defaultAudio();return m;}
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
Animation Store::importGif(const Model &m,const QString &path)const{
    // GIF декодируется ОДИН раз при импорте. Далее в модели только PNG и длительности.
    QImageReader reader(path,"gif");const auto size=reader.size();
    if(!reader.canRead()||!size.isValid()||size.width()>4096||size.height()>4096)return {};
    constexpr quint64 budget=maxAnimationBytes;
    const quint64 canvasBytes=quint64(m.width)*m.height*4;
    const auto count=reader.imageCount();
    if(count>int(maxAnimationFrames)||quint64(size.width())*size.height()*4*quint64(std::max(count,1))>budget||canvasBytes*quint64(std::max(count,1))>budget)return {};
    if(!QDir().mkpath(directory(m)+"/Images"))return {};
    Animation result;quint64 bytes=0;
    auto fail=[&]{for(const auto &f:result)QFile::remove(imagePath(m,f.image));return Animation{};};
    while(count>0?int(result.size())<count:reader.canRead()){
        if(result.size()>=maxAnimationFrames||canvasBytes*(result.size()+1)>budget)return fail();
        QImage frame=reader.read();if(frame.isNull())return fail();
        bytes+=quint64(frame.width())*frame.height()*4;
        if(bytes>budget)return fail();
        const auto filename=(id()+".png").toStdString();QSaveFile output(imagePath(m,filename));
        if(!output.open(QIODevice::WriteOnly)||!frame.save(&output,"PNG")||!output.commit())return fail();
        result.push_back({filename,std::clamp(reader.nextImageDelay()/1000.,minFrameSeconds,maxFrameSeconds)});
    }
    if(count>0&&int(result.size())!=count)return fail();
    return result;
}
namespace {
// Формат MIZERPK1: заголовок, JSON, затем файлы в отсортированном порядке из JSON.
// Длины проверяем до выделения памяти; имена путей не читаются из произвольных записей архива.
constexpr quint64 maxPackage=4ULL*1024*1024*1024,maxPng=128ULL*1024*1024,maxJson=16ULL*1024*1024;
bool copyBytes(QIODevice &from,QIODevice &to,quint64 length){
    while(length){auto chunk=from.read(qint64(std::min<quint64>(length,1024*1024)));
        if(chunk.isEmpty()||to.write(chunk)!=chunk.size())return false;length-=quint64(chunk.size());}
    return true;
}
}
bool Store::exportModel(const Model &m,const QString &path)const{
    QSaveFile file(path);if(!file.open(QIODevice::WriteOnly))return false;
    const auto json=QJsonDocument(encode(m)).toJson(QJsonDocument::Compact);
    if(quint64(json.size())>maxJson||file.write("MIZERPK1",8)!=8)return false;
    QDataStream stream(&file);stream<<quint64(json.size());
    if(file.write(json)!=json.size())return false;
    quint64 total=16+quint64(json.size());
    for(const auto &name:imageFiles(m)){
        if(safeImage(QJsonValue(qs(name)))!=name)return false;
        QFile input(imagePath(m,name));if(!input.open(QIODevice::ReadOnly))return false;
        const auto size=quint64(input.size());if(size==0||size>maxPng||total+size+8>maxPackage)return false;
        stream<<size;if(!copyBytes(input,file,size))return false;total+=size+8;
    }
    return stream.status()==QDataStream::Ok&&file.commit();
}
bool Store::importModel(const QString &path,Model &out)const{
    QFile file(path);if(!file.open(QIODevice::ReadOnly)||quint64(file.size())>maxPackage||file.read(8)!="MIZERPK1")return false;
    QDataStream stream(&file);quint64 length=0;stream>>length;
    if(length==0||length>maxJson||length>quint64(file.bytesAvailable()))return false;
    const auto json=QJsonDocument::fromJson(file.read(qint64(length)));
    if(!json.isObject())return false;
    const int schema=json.object().value("schema").toInt();
    if(schema<4||schema>13)return false;
    auto m=decode(id(),json.object());m.audioUuid=defaultAudio(); // UUID микрофона локален машине; используем локальное значение по умолчанию.
    const auto directoryPath=directory(m);
    if(!QDir().mkpath(directoryPath+"/Images"))return false;
    auto fail=[&]{QDir(directoryPath).removeRecursively();return false;};
    QSet<QString> names;
    for(const auto &name:imageFiles(m)){
        if(names.contains(qs(name).toLower()))return fail();names.insert(qs(name).toLower());
        quint64 size=0;stream>>size;
        if(size==0||size>maxPng||size>quint64(file.bytesAvailable()))return fail();
        const auto dest=imagePath(m,name);
        bool copied=false;{QFile output(dest);copied=output.open(QIODevice::WriteOnly)&&copyBytes(file,output,size);}
        if(!copied)return fail();
        QImageReader reader(dest,"png");
        if(!reader.canRead()||reader.size().isEmpty()||reader.read().isNull())return fail();
    }
    if(stream.status()!=QDataStream::Ok||!file.atEnd()||!save(m))return fail();
    out=std::move(m);return true;
}

}

