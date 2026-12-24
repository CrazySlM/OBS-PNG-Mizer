// SPDX-License-Identifier: GPL-2.0-or-later
#include "../src/canvas.hpp"
#include "../src/store.hpp"
#include <QTemporaryDir>
#include <QCoreApplication>
#include <QFile>
#include <QDir>
#include <cassert>
#include <iostream>
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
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
    model.levels[0].randomIdle=true;model.levels[0].groupMin=9;model.levels[0].groupMax=15;
    model.levels[0].idle.push_back({model.levels.front().image,3,7,.2,true,25});
    mizer::Submodel rage;rage.id="rage";rage.name="Rage";rage.overrides=mizer::Shake|mizer::Smooth;rage.smooth=0;rage.effects.shake=true;
    rage.levels={{-60,model.levels.front().image,{}}};mizer::syncMarkers(model,rage);model.submodels.push_back(rage);
    assert(store.save(model));
    const auto package=tmp.path()+"/test.pngmizer";assert(store.exportModel(model,package));
    mizer::Model imported;assert(store.importModel(package,imported));
    assert(imported.id!=model.id&&imported.width==1024&&imported.submodels.size()==1);
    assert(imported.levels[0].randomIdle&&imported.levels[0].groupMin==9&&imported.levels[0].groupMax==15);
    assert(imported.levels[0].idle[0].chance==25);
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
    previous.write(R"({"schema":4,"smooth":0.5,"effects":{"breath":true},"submodels":[{"id":"v4","name":"V4","inheritVoice":false,"smooth":0,"release":0.4,"inheritBreath":true,"inheritShake":false,"effects":{"shake":false}}]})");previous.close();
    found=false;for(const auto &m:store.loadAll())if(m.id==v4.id){
        found=true;const auto &sub=m.submodels.front();
        assert(sub.overrides==(mizer::VoiceMask|mizer::ShakeMask));
        const auto resolved=mizer::resolveProfile(m,"v4");
        assert(resolved.smooth==0&&resolved.release==.4&&resolved.effects.breath&&!resolved.effects.shake);
    }
    assert(found);
    std::cout<<"canvas and store tests passed\n";
}
