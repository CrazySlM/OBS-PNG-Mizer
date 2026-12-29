// SPDX-License-Identifier: GPL-2.0-or-later
#include "state.hpp"
#include <type_traits>
namespace mizer {
// Метки наследуются по значению dB, а не по индексу (индексы меняются при вставке).
static const Level *at(const std::vector<Level> &v,int db){
    const auto it=std::find_if(v.begin(),v.end(),[&](const auto &l){return l.db==db;});
    return it==v.end()?nullptr:&*it;
}
void syncMarkers(const Model &m,Submodel &sub){
    if(!sub.inheritMarkers)return;
    std::vector<Level> result;
    for(const auto &l:m.levels){
        if(const auto *own=at(sub.levels,l.db))result.push_back(*own);
        else {Level empty;empty.db=l.db;result.push_back(std::move(empty));}
    }
    sub.levels=std::move(result);
}
int moveMarker(Model &m,Submodel *sub,size_t index,int db){
    auto &levels=sub?sub->levels:m.levels;
    if(index==0||index>=levels.size()||db< -59||db>0)return -1;
    if(levels[index].db==db)return int(index);
    if(at(levels,db))return -1;
    if(sub)sub->inheritMarkers=false; // Первое изменение создаёт свой набор меток.
    const int previous=levels[index].db;
    // Перемещаем весь Level, включая PNG и таймеры. Ничего не меняем у соседей.
    const bool shared=std::any_of(m.submodels.begin(),m.submodels.end(),[&](const auto &s){
        return &s!=sub&&!s.inheritMarkers&&at(s.levels,previous);
    })||(sub&&at(m.levels,previous));
    for(auto &layer:m.layers){
        if(!sub){
            if(layer.markers.count(previous))layer.markers.insert(db);
            if(layer.poses.count(previous))layer.poses.emplace(db,layer.poses.at(previous));
            if(!shared){layer.markers.erase(previous);layer.poses.erase(previous);}
        }
        // Independent markers must not mutate another state's common pose map.
        remapLayerContext(layer,sub?sub->id:std::string{},previous,db);
        if(!sub)for(const auto &child:m.submodels)if(child.inheritMarkers)remapLayerContext(layer,child.id,previous,db);
    }
    levels[index].db=db;
    std::sort(levels.begin(),levels.end(),[](const Level &a,const Level &b){return a.db<b.db;});
    if(!sub)for(auto &child:m.submodels)if(child.inheritMarkers){
        for(auto &l:child.levels)if(l.db==previous)l.db=db;
        syncMarkers(m,child);
    }
    return int(std::find_if(levels.begin(),levels.end(),[db](const Level &l){return l.db==db;})-levels.begin());
}
VoiceProfile resolveProfile(const Model &m,const std::string &id){
    const auto it=std::find_if(m.submodels.begin(),m.submodels.end(),[&](const auto &s){return s.id==id;});
    if(it==m.submodels.end())return m;
    const auto &s=*it;
    VoiceProfile p=s;
    if(!(s.overrides&Smooth))p.smooth=m.smooth;
    if(!(s.overrides&Release))p.release=m.release;
    if(!(s.overrides&Hysteresis))p.hysteresis=m.hysteresis;
    if(!(s.overrides&Breath))p.effects.breath=m.effects.breath;
    if(!(s.overrides&BreathPercent))p.effects.breathPercent=m.effects.breathPercent;
    if(!(s.overrides&BreathPeriod))p.effects.breathPeriod=m.effects.breathPeriod;
    if(!(s.overrides&BreathMode))p.effects.breathMode=m.effects.breathMode;
    if(!(s.overrides&BreathAngle))p.effects.breathAngle=m.effects.breathAngle;
    if(!(s.overrides&Shake))p.effects.shake=m.effects.shake;
    if(!(s.overrides&ShakePixels))p.effects.shakePixels=m.effects.shakePixels;
    if(!(s.overrides&ShakeHz))p.effects.shakeHz=m.effects.shakeHz;
    if(!(s.overrides&ShakeMode))p.effects.shakeMode=m.effects.shakeMode;
    if(s.inheritMarkers){p.levels=m.levels;for(auto &l:p.levels){int db=l.db;l=Level{};l.db=db;if(auto *own=at(s.levels,db))l=*own;}}
    for(auto &l:p.levels){
        const auto *parent=at(m.levels,l.db);
        if(!parent){for(const auto &candidate:m.levels)if(candidate.db<=l.db)parent=&candidate;}
        if(l.image.empty()&&l.animation.empty()){
            l.image=!s.defaultImage.empty()?s.defaultImage:parent?parent->image:std::string{};
            if(s.defaultImage.empty()&&parent){l.animation=parent->animation;l.variations=parent->variations;}
        }
        // Не возвращаем обычное лицо при моргании мигрированной статической эмоции.
        if(!l.ownIdle&&s.defaultImage.empty()&&parent){
            l.idle=parent->idle;l.groupMin=parent->groupMin;l.groupMax=parent->groupMax;
        }
    }
    return p;
}
// Unknown or independent thresholds use the common base pose, preserving legacy packages.
Pose layerPose(const Model &,const Layer &l,const std::string &id,int db){
    if(!id.empty()){
        const auto c=l.contexts.find(id);
        if(c!=l.contexts.end()){
            const auto p=c->second.poses.find(db);
            if(p!=c->second.poses.end())return p->second;
            if(c->second.allPose)return *c->second.allPose;
        }
    }
    const auto exact=l.poses.find(db);
    if(exact!=l.poses.end())return exact->second;
    return l.pose(db);
}
std::optional<bool> layerVisibility(const Model &,const Layer &l,const std::string &id,int db){
    auto find=[&](const std::string &key,int marker)->std::optional<bool>{
        const auto it=l.contexts.find(key);if(it==l.contexts.end())return {};
        const auto p=it->second.visibility.find(marker);
        return p==it->second.visibility.end()?it->second.allVisible:std::optional<bool>{p->second};
    };
    if(!id.empty())if(auto value=find(id,db);value.has_value())return value;
    return find("",db);
}
bool hasLayerPose(const Layer &l,const std::string &id,std::optional<int> db){
    if(id.empty())return db?l.poses.count(*db)!=0:true;
    auto c=l.contexts.find(id);return c!=l.contexts.end()&&(db?c->second.poses.count(*db)!=0:c->second.allPose.has_value());
}
void setLayerPose(Layer &l,const std::string &id,std::optional<int> db,Pose p){
    if(id.empty()){
        if(db)l.poses[*db]=p;
        else{l.x=p.x;l.y=p.y;l.scale=p.scale;l.angle=p.angle;l.poses.clear();}
    }else{
        auto &c=l.contexts[id];
        if(db)c.poses[*db]=p;
        else{c.allPose=p;c.poses.clear();}
    }
}
void resetLayerPose(Layer &l,const std::string &id,std::optional<int> db){
    if(id.empty()){
        if(db){if(*db!=-60)l.poses.erase(*db);else l.poses.erase(-60);}
        else setLayerPose(l,{},std::nullopt,l.pose(-60));
    }else{
        const auto it=l.contexts.find(id);if(it==l.contexts.end())return;
        if(db)it->second.poses.erase(*db);
        else{it->second.poses.clear();it->second.allPose.reset();}
    }
}
void setLayerVisibility(Layer &l,const std::string &id,std::optional<int> db,bool value){
    auto &c=l.contexts[id];if(db)c.visibility[*db]=value;
    else{c.allVisible=value;c.visibility.clear();}
}
void resetLayerVisibility(Layer &l,const std::string &id,std::optional<int> db){
    auto it=l.contexts.find(id);if(it==l.contexts.end())return;
    if(db)it->second.visibility.erase(*db);
    else{it->second.allVisible.reset();it->second.visibility.clear();}
}
void remapLayerContext(Layer &l,const std::string &id,int from,int to,bool swap){
    const auto it=l.contexts.find(id);if(it==l.contexts.end())return;
    auto remap=[&](auto &values){
        using V=typename std::decay_t<decltype(values)>::mapped_type;
        std::optional<V> a,b;
        if(auto x=values.find(from);x!=values.end())a=x->second;
        if(auto x=values.find(to);x!=values.end())b=x->second;
        values.erase(from);values.erase(to);
        if(a)values[to]=*a;
        else if(b&&!swap)values[to]=*b;
        if(swap&&b)values[from]=*b;
    };
    remap(it->second.poses);remap(it->second.visibility);
}
void eraseLayerContextMarker(Layer &l,const std::string &id,int db){
    auto it=l.contexts.find(id);if(it==l.contexts.end())return;
    it->second.poses.erase(db);it->second.visibility.erase(db);
}
std::vector<std::string> imageFiles(const Model &m){
    std::vector<std::string> result;
    auto add=[&](const std::string &f){if(!f.empty())result.push_back(f);};
    auto clip=[&](const Animation &a){for(const auto &f:a){add(f.image);for(const auto &obj:f.objects)add(obj.image);}};
    auto scan=[&](const VoiceProfile &p){for(const auto &l:p.levels){add(l.image);clip(l.animation);for(const auto &v:l.variations)add(v);for(const auto &i:l.idle){add(i.image);clip(i.animation);}}};
    scan(m);for(const auto &s:m.submodels){scan(s);add(s.defaultImage);}
    for(const auto &l:m.layers){add(l.image);clip(l.animation);for(const auto &e:l.events){add(e.image);clip(e.animation);}}
    std::sort(result.begin(),result.end());result.erase(std::unique(result.begin(),result.end()),result.end());return result;
}
bool copyAudioSettings(Model &target,const Model &source){
    if(target.id!=source.id)return false;
    bool changed=target.audioUuid!=source.audioUuid;target.audioUuid=source.audioUuid;
    auto copy=[&](VoiceProfile &a,const VoiceProfile &b){
        changed|=a.smooth!=b.smooth||a.release!=b.release||a.hysteresis!=b.hysteresis;
        a.smooth=b.smooth;a.release=b.release;a.hysteresis=b.hysteresis;
    };
    copy(target,source);
    for(auto &a:target.submodels){
        const auto it=std::find_if(source.submodels.begin(),source.submodels.end(),[&](const auto &b){return a.id==b.id;});
        if(it==source.submodels.end())continue;
        copy(a,*it);const auto flags=(a.overrides&~uint32_t(VoiceMask))|(it->overrides&VoiceMask);
        changed|=flags!=a.overrides;a.overrides=flags;
    }
    return changed;
}
void Selection::toggle(const std::string &id){selected=active()==id?std::string{}:id;held.clear();}
void Selection::hold(const std::string &id,bool pressed){
    auto it=std::find(held.begin(),held.end(),id);
    if(pressed){if(it==held.end())held.push_back(id);}
    else if(it!=held.end())held.erase(it);
}
void Selection::validate(const Model &m){
    auto missing=[&](const std::string &id){return !id.empty()&&std::none_of(m.submodels.begin(),m.submodels.end(),[&](const auto &s){return s.id==id;});};
    if(missing(selected))selected.clear();
    held.erase(std::remove_if(held.begin(),held.end(),missing),held.end());
}
double State::interval(double min,double max) {
    return min==max?min:std::uniform_real_distribution<double>(min,max)(rng);
}
bool State::roll(int chance){
    // 0 и 100 не требуют работы генератора. Промежуточные шансы проверяются только по таймеру.
    return chance>=100||(chance>0&&std::uniform_int_distribution<int>(1,100)(rng)<=chance);
}
double animationDuration(const Animation &clip){
    double total=0;for(const auto &f:clip)total+=f.seconds;return total;
}
const std::string &Playback::advance(const Animation &clip,const std::string &fallback,double dt,bool loop){
    if(clip.empty())return fallback;
    if(index>=clip.size())reset();
    passed+=dt;
    while(passed>=clip[index].seconds){
        if(index+1==clip.size()&&!loop){passed=clip[index].seconds;break;}
        passed-=clip[index].seconds;index=(index+1)%clip.size();
    }
    return clip[index].image;
}
namespace {
bool has(const std::vector<std::string> &v,const std::string &id){return std::find(v.begin(),v.end(),id)!=v.end();}
void removeId(std::vector<std::string> &v,const std::string &id){v.erase(std::remove(v.begin(),v.end(),id),v.end());}
}
bool LayerPlayer::automaticFor(const Model &m,const Layer &l)const{
    const bool emotion=activeEmotion==l.emotionId&&(l.emotionId.empty()||std::any_of(m.submodels.begin(),m.submodels.end(),[&](const auto &s){return s.id==l.emotionId;}));
    const bool volume=activeDb>=l.minDb&&activeDb<=l.maxDb;
    switch(l.trigger){
    case LayerTrigger::Emotion:return emotion;
    case LayerTrigger::Volume:return volume;
    case LayerTrigger::Both:return emotion&&volume;
    default:return false;
    }
}
bool LayerPlayer::isVisible(const Layer &l)const{
    if(has(held,l.id))return true;
    auto it=overrides.find(l.id);if(it!=overrides.end())return it->second;
    if(auto c=contextVisible.find(l.id);c!=contextVisible.end())return c->second;
    if(l.trigger==LayerTrigger::Manual)return has(selected,l.id);
    auto state=automatic.find(l.id);return state!=automatic.end()&&state->second;
}
void LayerPlayer::bind(const Model &old,const Model &m){
    if(old.id!=m.id){choices.clear();selected.clear();held.clear();activeEmotion.clear();activeDb=-60;}
    // On save/model switch reevaluate automation; manual selections survive ordinary edits.
    automatic.clear();overrides.clear();contextVisible.clear();
    for(const auto &l:m.layers){
        auto it=old.id==m.id?std::find_if(old.layers.begin(),old.layers.end(),[&](const auto &x){return x.id==l.id;}):old.layers.end();
        if(it==old.layers.end()||it->enabled!=l.enabled||it->trigger!=l.trigger||it->group!=l.group){
            choices.erase(l.group);
            removeId(selected,l.id);if(l.enabled&&l.trigger==LayerTrigger::Manual)selected.push_back(l.id);
        }
        if(l.trigger!=LayerTrigger::Manual)automatic[l.id]=automaticFor(m,l);
        if(auto v=layerVisibility(m,l,activeEmotion,activeDb);v.has_value())contextVisible[l.id]=*v;
    }
    auto missing=[&](const std::string &id){return std::none_of(m.layers.begin(),m.layers.end(),[&](const auto &l){return l.id==id;});};
    selected.erase(std::remove_if(selected.begin(),selected.end(),missing),selected.end());
    held.erase(std::remove_if(held.begin(),held.end(),missing),held.end());
    hidden.clear();tracks.clear();
    for(size_t i=0;i<m.layers.size();++i)
        if(!m.layers[i].events.empty())initTrack(tracks[i],m.layers[i]);
    items.clear();rebuild(m);
}
Pose compose(Pose p,Pose q){
    const double r=p.angle*3.141592653589793/180, c=std::cos(r)*p.scale,s=std::sin(r)*p.scale;
    return {p.x+c*q.x-s*q.y,p.y+s*q.x+c*q.y,p.scale*q.scale,p.angle+q.angle};
}
Pose around(Pose p,double x,double y){
    p.x+=x;p.y+=y;
    return compose(p,{-x,-y});
}
Pose LayerPlayer::world(const Model &m,const Item &item) const{
    const Item *node=&item;
    Pose result;
    std::array<size_t,32> path{};
    for(size_t depth=0;depth<path.size();++depth){
        if(std::find(path.begin(),path.begin()+depth,node->index)!=path.begin()+depth)return {};
        path[depth]=node->index;
        const auto &l=m.layers[node->index];
        const Animation *clip=&l.animation;
        auto frameIndex=node->playback.index;
        const auto track=tracks.find(node->index);
        if(track!=tracks.end()&&track->second.playing>=0){
            clip=&l.events[size_t(track->second.playing)].animation;
            frameIndex=track->second.clip.index;
        }
        Pose p=layerPose(m,l,activeEmotion,activeDb);
        if(!l.anchors.empty())for(const auto &v:items){
            auto anchor=l.anchors.find(m.layers[v.index].id);
            if(anchor!=l.anchors.end()){p=compose(p,anchor->second);break;}
        }
        if(frameIndex<clip->size())p=compose(p,(*clip)[frameIndex].offset);
        result=compose(around(p,l.pivotX,l.pivotY),result);
        if(result.scale>1000||result.scale<.0001||std::abs(result.x)>1e7||std::abs(result.y)>1e7)return {};
        if(l.parent.empty())break;
        auto parent=std::find_if(items.begin(),items.end(),[&](const Item &v){return m.layers[v.index].id==l.parent;});
        if(parent!=items.end())node=&*parent;
        else {
            if(!l.followHidden)break;
            auto it=std::find_if(hidden.begin(),hidden.end(),[&](auto &v){return m.layers[v.first].id==l.parent;});
            if(it==hidden.end())break;
            node=&it->second;
        }
    }
    return result;
}
std::set<std::string> LayerPlayer::outfit(const Model &m)const{
    std::set<std::string> ids(selected.begin(),selected.end());
    for(auto &[group,id]:choices){
        if(!std::any_of(m.layers.begin(),m.layers.end(),[&](auto &l){return l.group==group&&l.exclusive;}))continue;
        if(std::none_of(m.layers.begin(),m.layers.end(),[&](auto &l){return l.group==group&&l.id==id;}))continue;
        for(auto &l:m.layers)if(l.group==group)ids.erase(l.id);
        ids.insert(id);
    }
    return ids;
}
void LayerPlayer::wear(const Model &m,const std::set<std::string> &ids){
    choices.clear();
    for(const auto &l:m.layers)if(l.trigger==LayerTrigger::Manual){
        removeId(selected,l.id);
        if(ids.count(l.id)){
            selected.push_back(l.id);
            if(!l.group.empty())choices[l.group]=l.id;
        }
    }
    rebuild(m);
}
void LayerPlayer::rebuild(const Model &m){
    std::map<std::string,size_t> winners;
    std::set<std::string> exclusive;
    for(const auto &l:m.layers)if(!l.group.empty()&&l.exclusive)exclusive.insert(l.group);
    for(size_t i=0;i<m.layers.size();++i){
        const auto &l=m.layers[i];
        if(!exclusive.count(l.group)||!l.allows(activeDb))continue;
        auto rank=[&](const Layer &v){
            if(has(held,v.id))return 4;
            if(v.trigger!=LayerTrigger::Manual||contextVisible.count(v.id))return isVisible(v)?3:0;
            if(choices[l.group]==v.id)return 2;
            return isVisible(v)?1:0;
        };
        if(!rank(l)&&(l.trigger!=LayerTrigger::Manual||contextVisible.count(l.id)))continue;
        auto it=winners.find(l.group);
        if(it==winners.end()||rank(l)>rank(m.layers[it->second]))winners[l.group]=i;
    }
    std::vector<Item> next;
    for(size_t i=0;i<m.layers.size();++i){
        const auto &l=m.layers[i];
        if(!l.allows(activeDb))continue;
        auto t=tracks.find(i);
        if(exclusive.count(l.group)){
            if(!winners.count(l.group)||winners[l.group]!=i)continue;
        }else if(!isVisible(l)&&(t==tracks.end()||t->second.playing<0||
            !l.events[size_t(t->second.playing)].reveal))continue;
        auto it=std::find_if(items.begin(),items.end(),[i](const auto &x){return x.index==i;});
        if(it!=items.end())next.push_back(std::move(*it));
        else {Item item{i,{}, {}};item.image=item.playback.advance(l.animation,l.image,0,true);next.push_back(std::move(item));}
    }
    // Only invisible ancestors explicitly requested by a child keep ticking.
    std::map<size_t,Item> retained;
    for(auto &v:next){
        const Layer *child=&m.layers[v.index];
        for(int depth=0;depth<32&&child->followHidden&&!child->parent.empty();++depth){
            auto it=std::find_if(m.layers.begin(),m.layers.end(),[&](auto &p){return p.id==child->parent;});
            if(it==m.layers.end())break;
            size_t i=size_t(it-m.layers.begin());
            if(retained.count(i)||std::any_of(next.begin(),next.end(),[i](auto &p){return p.index==i;}))break;
            auto old=std::find_if(items.begin(),items.end(),[i](auto &p){return p.index==i;});
            retained[i]=hidden.count(i)?hidden.at(i):old!=items.end()?*old:Item{i,{},{}};
            child=&*it;
        }
    }
    for(auto &v:next)if(hidden.count(v.index))v=hidden.at(v.index);
    hidden.swap(retained);
    items=std::move(next);
}
void LayerPlayer::updateContext(const Model &m,const std::string &emotion,int db){
    if(activeEmotion==emotion&&activeDb==db)return;
    const bool moved=activeDb!=db;
    activeEmotion=emotion;activeDb=db;
    bool changed=moved;
    for(const auto &l:m.layers){
        const auto v=layerVisibility(m,l,emotion,db);
        const auto old=contextVisible.find(l.id);
        const bool different=v.has_value()!=(old!=contextVisible.end())||(v.has_value()&&old!=contextVisible.end()&&*v!=old->second);
        if(different){
            if(v)contextVisible[l.id]=*v;else contextVisible.erase(l.id);
            overrides.erase(l.id);changed=true;
        }
    }
    for(const auto &l:m.layers){
        if(l.trigger==LayerTrigger::Manual)continue;
        auto &previous=automatic[l.id];const bool next=automaticFor(m,l);
        if(next!=previous){previous=next;overrides.erase(l.id);changed=true;}
    }
    for(auto &[i,t]:tracks){
        const auto &l=m.layers[i];
        if(!l.allows(db)||(t.playing>=0&&moved&&!l.events[size_t(t.playing)].keep)){
            initTrack(t,l);changed=true;
        }
    }
    if(changed)rebuild(m);
}
void LayerPlayer::toggle(const Model &m,const std::string &id){
    const auto it=std::find_if(m.layers.begin(),m.layers.end(),[&](const auto &l){return l.id==id;});
    if(it==m.layers.end())return;
    if(it->trigger==LayerTrigger::Manual&&!contextVisible.count(id)&&!it->group.empty()&&
        std::any_of(m.layers.begin(),m.layers.end(),[&](auto &l){return l.group==it->group&&l.exclusive;})){
        choices[it->group]=id;rebuild(m);return;
    }
    if(it->trigger!=LayerTrigger::Manual||contextVisible.count(id)){
        overrides[id]=!isVisible(*it);
    }else if(has(selected,id))removeId(selected,id);else selected.push_back(id);
    rebuild(m);
}
void LayerPlayer::hold(const Model &m,const std::string &id,bool pressed){
    if(std::none_of(m.layers.begin(),m.layers.end(),[&](const auto &l){return l.id==id;}))return;
    if(pressed){if(has(held,id))return;held.push_back(id);}else removeId(held,id);
    rebuild(m);
}
double LayerPlayer::delay(const LayerIdle &e){
    return std::uniform_real_distribution<double>(e.minSeconds,e.maxSeconds)(random);
}
void LayerPlayer::initTrack(Track &t,const Layer &l){
    t=Track{};
    for(const auto &e:l.events)t.waits.push_back(delay(e));
}
bool LayerPlayer::playEvent(const Model &m,const std::string &id,size_t j){
    for(auto &[i,t]:tracks){
        auto &l=m.layers[i];
        if(l.id!=id||j>=l.events.size()||!l.allows(activeDb))continue;
        auto &e=l.events[j];
        if(!e.reveal&&std::none_of(items.begin(),items.end(),[i](auto &v){return v.index==i;}))return false;
        t.playing=int(j);t.left=e.animation.empty()?e.duration:animationDuration(e.animation);
        t.clip.reset();t.image=t.clip.advance(e.animation,e.image,0,false);
        rebuild(m);return true;
    }
    return false;
}
void LayerPlayer::step(const Model &m,double dt){
    for(auto &[i,v]:hidden)v.image=v.playback.advance(m.layers[i].animation,m.layers[i].image,dt,true);
    bool changed=false;
    for(auto &[index,t]:tracks){
        const auto &l=m.layers[index];
        if(!l.allows(activeDb))continue;
        const bool shown=!l.group.empty()&&l.exclusive?
            std::any_of(items.begin(),items.end(),[&](auto &v){return v.index==index;}):isVisible(l);
        if(t.playing>=0){
            const auto &e=l.events[size_t(t.playing)];
            if((!shown&&!e.reveal)||(t.left-=dt)<=1e-9){
                t.waits[size_t(t.playing)]=delay(e);
                t.playing=-1;changed=true;
            }else t.image=t.clip.advance(e.animation,e.image,dt,false);
            continue;
        }
        // Events on one layer take turns. Other layers run independently.
        for(size_t j=0;j<l.events.size();++j){
            const auto &e=l.events[j];
            if(e.automatic&&e.enabled&&e.chance&&(shown||e.reveal))t.waits[j]-=dt;
        }
        // Rotate priority so equal, short intervals cannot starve later events.
        for(size_t k=0;k<l.events.size();++k){
            const size_t j=(t.next+k)%l.events.size();
            const auto &e=l.events[j];
            if(!e.automatic||!e.enabled||!e.chance||(!shown&&!e.reveal)||t.waits[j]>1e-9)continue;
            if(std::uniform_int_distribution<int>(1,100)(random)>e.chance){
                t.waits[j]=delay(e);continue;
            }
            t.next=j+1;t.playing=int(j);t.left=e.animation.empty()?e.duration:animationDuration(e.animation);
            t.clip.reset();t.image=t.clip.advance(e.animation,e.image,0,false);
            changed=true;break;
        }
    }
    if(changed)rebuild(m);
    for(auto &item:items){
        const auto &l=m.layers[item.index];
        auto it=tracks.find(item.index);
        if(it!=tracks.end()&&it->second.playing>=0)item.image=it->second.image;
        else item.image=item.playback.advance(l.animation,l.image,dt,true);
    }
}
std::set<std::string> activeImageFiles(const Model &m,const std::string &id,const LayerPlayer &player){
    std::set<std::string> files;
    auto add=[&](const std::string &name){if(!name.empty())files.insert(name);};
    auto clip=[&](const Animation &a){for(const auto &f:a){add(f.image);for(const auto &o:f.objects)add(o.image);}};
    const auto profile=resolveProfile(m,id);
    for(const auto &level:profile.levels){
        add(level.image);clip(level.animation);for(const auto &name:level.variations)add(name);
        // Keep named reactions for the active state immediately callable, even
        // if manual-only; never preload reactions of unrelated states.
        for(const auto &e:level.idle){add(e.image);clip(e.animation);}
    }
    std::set<size_t> visible;
    for(const auto &item:player.visible())visible.insert(item.index);
    // A temporary manual visibility override can expire after visiting another
    // level. Include the default winners as well as today's override winners.
    auto withoutOverrides=player;withoutOverrides.bind(m,m);
    for(const auto &level:profile.levels){
        auto candidate=player;candidate.updateContext(m,id,level.db);
        for(const auto &item:candidate.visible())visible.insert(item.index);
        auto defaults=withoutOverrides;defaults.updateContext(m,id,level.db);
        for(const auto &item:defaults.visible())visible.insert(item.index);
        for(size_t n=0;n<m.layers.size();++n){
            const auto &l=m.layers[n];if(!l.allows(level.db))continue;
            for(const auto &e:l.events)if(e.reveal&&e.automatic&&e.enabled&&e.chance>0){
                visible.insert(n);break;
            }
        }
    }
    for(size_t index:visible)if(index<m.layers.size()){
        const auto &l=m.layers[index];add(l.image);clip(l.animation);
        for(const auto &event:l.events){add(event.image);clip(event.animation);}
    }
    return files;
}
const Level &State::baseLevel(const VoiceProfile &m)const{
    const auto &l=m.levels[active];return l.image.empty()&&l.animation.empty()?m.levels.front():l;
}
void State::chooseVariation(const Level &l){
    if(active>=lastVariant.size()||l.variations.empty()||l.image.empty())return;
    auto &last=lastVariant[active];
    const size_t count=1+l.variations.size();
    auto &bag=bags[active];
    if(bag.empty()){
        for(size_t n=0;n<count;++n)bag.push_back(static_cast<uint8_t>(n));
        std::shuffle(bag.begin(),bag.end(),rng);
        if(bag.back()==last)std::swap(bag.back(),bag.front());
    }
    last=bag.back();bag.pop_back();
}
void State::enter(const VoiceProfile &m,size_t level){
    active=level;idleIndex=-1;idleLeft=0;manual=false;idleStarted=false;lowerFor=0;
    basePlayback.reset();idlePlayback.reset();
    variationElapsed=0;
    const auto &base=baseLevel(m);
    if(active<lastVariant.size()&&(variationMode!=0||lastVariant[active]>base.variations.size()))
        chooseVariation(base);
    timers.clear();candidates.clear();groupLeft=0;
    const auto &l=m.levels[level];
    for(size_t j=0;j<l.idle.size();++j){
        const auto &i=l.idle[j];
        if(!i.automatic||!i.enabled||i.chance<=0||(i.image.empty()&&i.animation.empty()))continue;
        if(i.independent)timers.push_back({j,interval(i.minSeconds,i.maxSeconds)});
        else candidates.push_back(j);
    }
    if(!candidates.empty())groupLeft=interval(l.groupMin,l.groupMax);
}
void State::startIdle(const VoiceProfile &m,size_t level,size_t index,bool fromButton){
    const auto &i=m.levels[level].idle[index];
    idleLevel=level;idleIndex=int(index);manual=fromButton;idlePlayback.reset();idleStarted=true;
    idleLeft=i.animation.empty()?i.duration:animationDuration(i.animation);
}
void State::finishIdle(const VoiceProfile &m){
    if(idleIndex<0)return;
    if(!manual){
        const auto &l=m.levels[idleLevel];const auto &i=l.idle[size_t(idleIndex)];
        if(i.independent){for(auto &t:timers)if(t.index==size_t(idleIndex)){t.left=interval(i.minSeconds,i.maxSeconds);break;}}
        else groupLeft=interval(l.groupMin,l.groupMax);
    }
    idleIndex=-1;manual=false;idleLeft=0;
}
bool State::triggerIdle(const VoiceProfile &m,size_t level,size_t index,bool previewTest){
    if(level>=m.levels.size()||index>=m.levels[level].idle.size())return false;
    const auto &i=m.levels[level].idle[index];
    // Именованное событие можно запустить вручную даже при выключенном автозапуске.
    if((!previewTest&&(!i.button||i.name.empty()))||(i.image.empty()&&i.animation.empty()))return false;
    finishIdle(m);startIdle(m,level,index,true);return true;
}
void State::reset(const VoiceProfile &m) {
    for(auto &bag:bags)bag.clear();
    lastVariant.fill(255);filtered=-60;clock=0;enter(m,0);
}
Frame State::step(const VoiceProfile &m, double db, double dt) {
    dt = std::clamp(dt, 0., .2);
    db = std::clamp(std::isfinite(db) ? db : -60., -60., 0.);
    // Быстрый подъём, сглаженный спад и задержка предотвращают дребезг.
    filtered = db >= filtered || m.smooth <= 0 ? db :
        filtered + (db - filtered) * (1 - std::exp(-dt / m.smooth));
    size_t target = 0;
    for (size_t j = 1; j < m.levels.size(); ++j)
        if (filtered >= m.levels[j].db) target = j;
    const size_t previous = active;
    if(idleIndex>=0&&!m.levels[idleLevel].idle[size_t(idleIndex)].interrupt&&idleLeft>dt)target=active;
    if (target > active) enter(m, target);
    else if (target < active && (filtered <= m.levels[active].db - m.hysteresis || db <= -60.)) {
        lowerFor += dt;
        if (lowerFor >= m.release) enter(m, target);
    } else lowerFor = 0;
    const auto &level=m.levels[active];
    const bool same=active==previous;
    const bool wasIdle=idleIndex>=0;
    if(same){
        // Общий и индивидуальные таймеры сосуществуют; один IDLE в кадре.
        if(!candidates.empty()&&(idleIndex<0||manual||m.levels[idleLevel].idle[size_t(idleIndex)].independent))groupLeft-=dt;
        for(auto &t:timers)if(idleIndex<0||manual||t.index!=size_t(idleIndex))t.left-=dt;
        if(idleIndex>=0&&(idleLeft-=dt)<=1e-9)finishIdle(m);
        if(idleIndex<0){
            // Просроченные личные таймеры получают приоритет, общий ждёт.
            for(auto &t:timers)if(t.left<=1e-9){
                const auto &i=level.idle[t.index];
                if(roll(i.chance)){startIdle(m,active,t.index,false);break;}
                t.left=interval(i.minSeconds,i.maxSeconds);
            }
            if(idleIndex<0&&!candidates.empty()&&groupLeft<=1e-9){
                const auto j=candidates.size()==1?candidates.front():candidates[std::uniform_int_distribution<size_t>(0,candidates.size()-1)(rng)];
                if(roll(level.idle[j].chance))startIdle(m,active,j,false);
                else groupLeft=interval(level.groupMin,level.groupMax);
            }
        }
    }
    Frame f;f.level=active;f.db=filtered;
    if(idleIndex>=0){
        const auto &i=m.levels[idleLevel].idle[size_t(idleIndex)];
        // Новый IDLE всегда начинается с кадра 0, в том числе после завершения предыдущего.
        f.image=idlePlayback.advance(i.animation,i.image,idleStarted?0:dt,false);idleStarted=false;
        if(!i.animation.empty())f.objects=i.animation[idlePlayback.index].objects;
        if(i.keepBase){
            const auto &base=baseLevel(m);
            f.image=basePlayback.advance(base.animation,base.image,dt,true);
        }
    }else{
        const auto &l=baseLevel(m);
        const auto advance=same&&!wasIdle?dt:0.;
        double clipDt=advance;
        if(active<lastVariant.size()&&!l.variations.empty()&&!l.image.empty()){
            if(variationMode!=1)variationElapsed+=advance;
            if(variationMode!=1&&variationElapsed+1e-9>=variationSeconds){
                // Advance at most once after a stalled frame.
                variationElapsed=std::max(0.,variationElapsed-variationSeconds);
                if(variationElapsed>=variationSeconds)variationElapsed=std::fmod(variationElapsed,variationSeconds);
                chooseVariation(l);
                basePlayback.reset();clipDt=0;
            }
            const auto variant=lastVariant[active];
            if(variant)f.image=l.variations[variant-1];
            else f.image=basePlayback.advance(l.animation,l.image,clipDt,true);
        }else f.image=basePlayback.advance(l.animation,l.image,clipDt,true);
    }
    clock += dt;
    const auto &e=m.effects;
    constexpr double tau=6.283185307179586;
    auto gainFor=[&](int mode){
        return mode==0 ? 1. : mode==1 ? (active>0?1.:0.) :
            (active>0?std::clamp((filtered+60)/60,0.,1.):0.);
    };
    if(e.breath){
        const double gain=gainFor(e.breathMode),phase=clock*tau/e.breathPeriod;
        f.scale=1+e.breathPercent*.01*gain*(.5-.5*std::cos(phase));
        if(e.breathAngle!=0)f.angle=e.breathAngle*gain*std::sin(phase);
    }
    if(e.shake) {
        double gain=gainFor(e.shakeMode);
        f.dx=e.shakePixels*gain*std::sin(clock*tau*e.shakeHz);
        f.dy=e.shakePixels*gain*std::sin(clock*tau*e.shakeHz*.73);
    }
    return f;
}
}


