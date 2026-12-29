// SPDX-License-Identifier: GPL-2.0-or-later
#include "../src/canvas.hpp"
#include "../src/releases.hpp"
#include "../src/store.hpp"
#include <QTemporaryDir>
#include <QCoreApplication>
#include <QFile>
#include <QDataStream>
#include <QDir>
#include <cassert>
#include <iostream>
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    {
        using namespace mizer;
        QJsonArray tags;
        auto add=[&](QString tag,bool preview=false,bool draft=false){
            tags.append(QJsonObject{{"tag_name",tag},{"draft",draft},{"prerelease",preview}});
        };
        add("v1.3.0");add("v2.0.0");add("v3.0.0",false,true);add("v2.1.0-rc1",true);
        add("v2.9.0/redirect");add("v4.0.0-beta");
        assert(updateTag(tags,false,"2.0.0").isEmpty());
        assert(updateTag(tags,true,"2.0.0")=="v4.0.0-beta");
        add("v2.10.0");add("v2.9.0");add("v3.9.0",true);
        assert(updateTag(tags,false,"2.0.0")=="v2.10.0");
        assert(updateTag(tags,false,"2.10.0").isEmpty());
        auto stable=stableRedirect("https://github.com/CrazySlM/OBS-PNG-Mizer/releases/tag/v2.1.0");
        assert(updateTag(stable,false,"2.0.0")=="v2.1.0");
        assert(updateTag(stable,false,"2.1.0").isEmpty());
        assert(stableRedirect("/CrazySlM/OBS-PNG-Mizer/releases/tag/v2.1.1-rc1").isEmpty());
        assert(stableRedirect("https://other.example/CrazySlM/OBS-PNG-Mizer/releases/tag/v9.0.0").isEmpty());
        assert(stableRedirect("/CrazySlM/OBS-PNG-Mizer/releases/tag/v9.0.0/path").isEmpty());
        assert(updateTag(releaseList(tags),false,"2.0.0")=="v2.10.0");
        assert(releaseList({QJsonObject{{"tag_name","v2.1.0"}}}).isEmpty());
    }
    QImage dot(20,20,QImage::Format_RGBA8888);dot.fill(Qt::transparent);
    assert(mizer::textureBounds(dot)==QRect(0,0,1,1));
    dot.setPixelColor(10,7,Qt::white);assert(mizer::textureBounds(dot)==QRect(9,6,3,3));
    dot.setPixelColor(0,0,Qt::white);assert(mizer::textureBounds(dot)==QRect(0,0,12,9));
    QImage wide(100,50,QImage::Format_RGBA8888);wide.fill(Qt::red);
    const auto a=mizer::fitCanvas(wide,200,100);
    assert(a.size()==QSize(200,100));assert(a.pixelColor(199,99).red()==255);
    const auto b=mizer::fitCanvas(wide,100,100);
    assert(b.pixelColor(50,0).alpha()==0);assert(b.pixelColor(50,99).red()==255);
    QImage tall(40,80,QImage::Format_RGBA8888);tall.fill(Qt::green);
    const auto c=mizer::fitCanvas(tall,200,100);
    assert(c.pixelColor(0,50).alpha()==0);assert(c.pixelColor(100,50).green()==255);
    assert(mizer::fitCanvas({},200,100).isNull());

    QTemporaryDir tmp;assert(tmp.isValid());
    mizer::Store store(tmp.path());
    auto model=store.create("Wide");
    assert(model.width==512&&model.height==512);
    model.width=1024;model.height=512;
    assert(store.save(model));assert(store.saveLanguage("en"));assert(store.saveActive(model.id));
    const auto loaded=store.loadAll();assert(loaded.size()==1&&loaded[0].width==1024&&loaded[0].height==512);
    assert(store.language()=="en"&&store.active()==model.id);
    const auto png=tmp.path()+"/test.png";assert(wide.save(png));
    model.levels.front().image=store.importPng(model,png);assert(!model.levels.front().image.empty());
    model.levels.push_back({-30,model.levels.front().image,{}});
    model.levels[0].groupMin=9;model.levels[0].groupMax=15;
    model.levels[0].idle.push_back({model.levels.front().image,3,7,.2,true,25});
    model.levels[0].idle[0].name="Blink";model.levels[0].idle[0].independent=true;
    // Маленький GIF с двумя кадрами: проверяем реальное Qt-декодирование, а не только метаданные.
    QFile gif(tmp.path()+"/two.gif");assert(gif.open(QIODevice::WriteOnly));
    gif.write(QByteArray::fromBase64("R0lGODlhBAAEAPAAAP8AAAAAACH/C05FVFNDQVBFMi4wAwEAAAAh+QQADAAAACwAAAAABAAEAAACBISPCQUAIfkEAAwAAAAsAAAAAAQABACAAAD/AAAAAgSEjwkFADs="));gif.close();
    auto anim=store.importGif(model,gif.fileName());assert(anim.size()==2);
    assert(std::abs(anim[0].seconds-.12)<.001&&std::abs(anim[1].seconds-.12)<.001);
    assert(QImage(store.imagePath(model,anim[0].image)).pixelColor(0,0)==QColor(Qt::red));
    assert(QImage(store.imagePath(model,anim[1].image)).pixelColor(0,0)==QColor(Qt::blue));
    model.levels[0].animation=anim;model.levels[0].image=anim.front().image;
    model.levels[0].idle[0].animation=anim;model.levels[0].idle[0].image=anim.front().image;
    mizer::Submodel rage;rage.id="rage";rage.name="Rage";rage.overrides=mizer::Shake|mizer::Smooth;rage.smooth=0;rage.effects.shake=true;
    rage.levels={{-60,model.levels.front().image,{}}};mizer::syncMarkers(model,rage);model.submodels.push_back(rage);
    assert(store.save(model));
    model.levels[0].label="Quiet";
    model.levels[0].idle[0].keepBase=true;
    model.levels[0].idle[0].animation[0].objects.push_back({anim.back().image,7,-9,.4,30,67});
    mizer::Layer layer;layer.id="layer";layer.name="Hat";layer.image=anim.front().image;layer.animation=anim;layer.x=12;layer.y=-14;layer.scale=.8;layer.angle=5;layer.behind=true;layer.enabled=true;
    layer.part=true;layer.pivotX=42;layer.pivotY=-120;layer.animation[1].offset={5,-12,1.2,45};
    layer.trigger=mizer::LayerTrigger::Both;layer.emotionId="rage";layer.minDb=-30;layer.maxDb=-10;
    layer.restricted=true;layer.markers={-30};layer.followShake=false;layer.followSway=false;
    layer.poses[-30]={4,5,.7,8};mizer::setLayerPose(layer,"rage",std::nullopt,{8,9,.8,10});mizer::setLayerPose(layer,"rage",-30,{12,13,.9,14});mizer::setLayerVisibility(layer,"rage",-30,false);model.variationMode=1;model.variationMs=230;
    mizer::LayerIdle ev;ev.image=store.importPng(model,png);ev.reveal=true;ev.keep=false;ev.automatic=false;ev.name="Manual example";
    ev.animation={{ev.image,.15},{anim.front().image,.22}};layer.events.push_back(ev);
    layer.group="Hair";layer.exclusive=layer.locked=layer.followHidden=true;
    layer.anchors["hair"]={3,5,.8,45};model.looks["Blue"]={"layer"};
    model.layers.push_back(layer);model.audioUuid="individual";
    const auto extra=store.importPng(model,png);assert(!extra.empty());
    model.levels[0].variations={extra};assert(store.save(model));
    auto draft=model;draft.name="Unsaved";draft.layers.clear();assert(!store.equivalent(model,draft));assert(store.equivalent(model,model));
    assert(store.saveDefaultAudio("local-mic"));assert(store.defaultAudio()=="local-mic");assert(store.create("New").audioUuid=="local-mic");
    const auto committed=store.loadAll();assert(committed.size()==1&&committed[0].name==model.name&&committed[0].audioUuid=="individual"&&committed[0].layers.size()==1);
    const auto package=tmp.path()+"/test.pngmizer";assert(store.exportModel(model,package));
    mizer::Model imported;assert(store.importModel(package,imported));
    assert(imported.audioUuid=="local-mic"&&imported.layers.size()==1);
    const auto &restored=imported.layers.front();assert(restored.id=="layer"&&restored.name=="Hat"&&restored.animation.size()==2&&restored.x==12&&restored.y==-14&&restored.scale==.8&&restored.angle==5&&restored.behind&&restored.enabled);
    assert(restored.part&&restored.pivotX==42&&restored.pivotY==-120);
    const auto offset=restored.animation[1].offset;
    assert(offset.x==5&&offset.y==-12&&offset.scale==1.2&&offset.angle==45);
    assert(imported.variationMode==1&&imported.variationMs==230);
    assert(restored.group=="Hair"&&restored.exclusive&&restored.locked&&restored.followHidden);
    assert(imported.looks==model.looks&&restored.anchors.at("hair").angle==45);
    assert(restored.restricted&&restored.markers==layer.markers&&restored.pose(-30).x==4);
    assert(!restored.followShake&&!restored.followSway&&restored.followBreath);
    assert(restored.events.size()==1&&restored.events[0].reveal&&!restored.events[0].keep);
    assert(!restored.events[0].automatic&&restored.events[0].name=="Manual example");
    assert(mizer::layerPose(imported,restored,"rage",-30).x==12);
    assert(mizer::layerPose(imported,restored,"rage",-60).x==8);
    assert(mizer::layerVisibility(imported,restored,"rage",-30)==false);
    assert(restored.events[0].animation.size()==2&&QFile::exists(store.imagePath(imported,ev.image)));
    assert(restored.trigger==mizer::LayerTrigger::Both&&restored.emotionId=="rage"&&restored.minDb==-30&&restored.maxDb==-10);
    assert(imported.levels[0].label=="Quiet"&&imported.levels[0].idle[0].keepBase);
    const auto &obj=imported.levels[0].idle[0].animation[0].objects.at(0);
    assert(obj.opacity==67&&obj.x==7&&obj.y==-9&&obj.angle==30&&obj.image==anim.back().image);
    assert(imported.levels[0].variations==model.levels[0].variations&&QFile::exists(store.imagePath(imported,extra)));
    assert(imported.id!=model.id&&imported.width==1024&&imported.submodels.size()==1);
    assert(imported.levels[0].groupMin==9&&imported.levels[0].groupMax==15);
    assert(imported.levels[0].idle[0].chance==25);
    assert(imported.levels[0].idle[0].independent&&imported.levels[0].idle[0].name=="Blink");
    assert(imported.levels[0].animation.size()==2&&imported.levels[0].idle[0].animation.size()==2);
    assert(imported.effects.breath&&imported.effects.shake&&imported.effects.breathMode==2);

    assert(imported.submodels.front().effects.shake&&imported.submodels.front().overrides==(mizer::Shake|mizer::Smooth));
    assert(QFile::exists(store.imagePath(imported,model.levels.front().image)));
    QFile bad(tmp.path()+"/bad.pngmizer");assert(bad.open(QIODevice::WriteOnly));bad.write("MIZERPK1");bad.close();
    assert(!store.importModel(bad.fileName(),imported));
    // Миграция schema 3: сохранённый ID позволяет оставить старую клавишу toggle.
    auto legacy=store.create("Legacy");assert(store.save(legacy));
    QFile old(store.directory(legacy)+"/model.json");assert(old.open(QIODevice::WriteOnly|QIODevice::Truncate));
    old.write(R"({"schema":3,"name":"Legacy","emotions":[{"id":"old","name":"Old","image":"old.png","duration":2}]})");old.close();
    bool found=false;for(const auto &m:store.loadAll())if(m.id==legacy.id){
        found=true;assert(m.submodels.size()==1&&m.submodels[0].id=="old");
        assert(mizer::resolveProfile(m,"old").levels[0].image=="old.png");
    }
    assert(found);
    auto v4=store.create("Schema4");assert(store.save(v4));
    QFile previous(store.directory(v4)+"/model.json");assert(previous.open(QIODevice::WriteOnly|QIODevice::Truncate));
    previous.write(R"({"schema":4,"levels":[{"db":-60,"randomIdle":false,"idle":[{"image":"old.png"}]},{"db":-30,"randomIdle":true,"idle":[{"image":"other.png"}]}],"smooth":0.5,"effects":{"breath":true},"submodels":[{"id":"v4","name":"V4","inheritVoice":false,"smooth":0,"release":0.4,"inheritBreath":true,"inheritShake":false,"effects":{"shake":false}}]})");previous.close();
    found=false;for(const auto &m:store.loadAll())if(m.id==v4.id){
        found=true;assert(m.layers.empty());const auto &sub=m.submodels.front();
        assert(sub.overrides==(mizer::VoiceMask|mizer::ShakeMask));
        assert(m.levels[0].idle[0].independent&&!m.levels[1].idle[0].independent);
        const auto resolved=mizer::resolveProfile(m,"v4");
        assert(resolved.smooth==0&&resolved.release==.4&&resolved.effects.breath&&!resolved.effects.shake);
    }
    assert(found);
    // Independent 1.0 fixture: never use the current serializer to generate legacy JSON.
    {
        QFile legacy(tmp.path()+"/legacy.pngmizer");assert(legacy.open(QIODevice::WriteOnly));
        QByteArray json=R"({"schema":8,"name":"1.0","levels":[{"db":-60,"image":"a.png","variations":["b.png"]}],"layers":[{"id":"old","image":"a.png","enabled":true}]})";
        QFile pixels(png);assert(pixels.open(QIODevice::ReadOnly));auto bytes=pixels.readAll();
        legacy.write("MIZERPK1",8);QDataStream stream(&legacy);stream<<quint64(json.size());legacy.write(json);
        for(int i=0;i<2;++i){stream<<quint64(bytes.size());legacy.write(bytes);}legacy.close();
        mizer::Model oldModel;assert(store.importModel(legacy.fileName(),oldModel));
        assert(oldModel.variationMode==2&&oldModel.variationMs==1000&&oldModel.levels[0].variations.size()==1);
        auto &l=oldModel.layers.at(0);assert(l.followShake&&l.followBreath&&l.followSway&&!l.restricted&&l.events.empty());
        assert(store.exportModel(oldModel,tmp.path()+"/migrated.pngmizer"));
        mizer::Model round;assert(store.importModel(tmp.path()+"/migrated.pngmizer",round));
        round.id=oldModel.id;assert(store.equivalent(round,oldModel));
    }
    {
        auto inherited=model;inherited.variationMode=-1;inherited.variationMs=0;
        assert(store.exportModel(inherited,tmp.path()+"/inherited.pngmizer"));
        mizer::Model migratedSettings;assert(store.importModel(tmp.path()+"/inherited.pngmizer",migratedSettings));
        assert(migratedSettings.variationMode==2&&migratedSettings.variationMs==1000);
    }
    // Schema 7 models have no automatic rules or variations, preserving manual behavior.
    auto v7=store.create("Schema7");assert(store.save(v7));
    QFile prior(store.directory(v7)+"/model.json");assert(prior.open(QIODevice::WriteOnly|QIODevice::Truncate));
    prior.write(R"({"schema":7,"levels":[{"db":-60,"image":"old.png"}],"layers":[{"id":"old","image":"old.png","enabled":true}]})");prior.close();
    found=false;for(const auto &m:store.loadAll())if(m.id==v7.id){
        found=true;assert(m.levels[0].variations.empty()&&m.layers[0].trigger==mizer::LayerTrigger::Manual&&m.layers[0].enabled);
    }
    assert(found);
    std::cout<<"canvas and store tests passed\n";
}

