// SPDX-License-Identifier: GPL-2.0-or-later
#include "../src/canvas.hpp"
#include "../src/store.hpp"
#include <QTemporaryDir>
#include <QCoreApplication>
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
    std::cout<<"canvas and store tests passed\n";
}
