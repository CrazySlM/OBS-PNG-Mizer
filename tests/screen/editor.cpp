// SPDX-License-Identifier: GPL-2.0-or-later
#include "../../src/window.hpp"
#include "../../src/outputs.hpp"
#include <QApplication>
#include <QDialog>
#include <QEnterEvent>
#include <QFocusEvent>
#include "../../src/animation_dialog.hpp"
#include "../../src/i18n.hpp"
#include <QTemporaryDir>
#include <QPainter>
#include <QTimer>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QTabBar>
#include <QImageReader>
#include <QDebug>
#include <QSlider>
#include <QKeyEvent>
#include <QMessageBox>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QFontMetrics>
#include <QScreen>
#include <QScrollBar>
#include <QTabWidget>
namespace mizer {
// Only OBS services are replaced. Widgets, model storage and rendering of the window are production code.
Hotkeys::Hotkeys(Engine &e):engine(e){}
Hotkeys::~Hotkeys()=default;
void Hotkeys::sync(const std::vector<Model>&){}
namespace {
struct PreviewActions {
    Engine *idleEngine=nullptr,*eventEngine=nullptr;
    bool idleForced=false;
    size_t modelBinds=0;
    int idleDb=0;
    std::string idleName,eventId;
    size_t eventIndex=0;
} actions;
}
Engine::Engine()=default;
Engine::~Engine()=default;
void Engine::setModel(Model m,QString dir){
    ++actions.modelBinds;layerPlayer.bind(current.model,m);current={m,dir,1};selection.validate(current.model);
}
void Engine::reconnectAudio(){}
void Engine::configureMusic(const MusicSettings&){}
void Engine::releasePreviewTextures(){}
void Engine::clearEmotion(){selection.clear();}
void Engine::triggerEmotion(const std::string&modelId,const std::string&id){if(modelId==current.model.id)selection.toggle(id);}
void Engine::holdSubmodel(const std::string&modelId,const std::string&id,bool pressed){if(modelId==current.model.id)selection.hold(id,pressed);}
std::set<std::string> Engine::outfit(){return layerPlayer.outfit(current.model);}
void Engine::wear(const std::string&modelId,const std::set<std::string>& ids){if(modelId==current.model.id)layerPlayer.wear(current.model,ids);}
void Engine::toggleLayer(const std::string&modelId,const std::string&id){if(modelId==current.model.id)layerPlayer.toggle(current.model,id);}
bool Engine::playEvent(const std::string&modelId,const std::string &id,size_t j){
    if(modelId!=current.model.id)return false;
    actions.eventEngine=this;actions.eventId=id;actions.eventIndex=j;
    return layerPlayer.playEvent(current.model,id,j);
}
void Engine::triggerIdle(const std::string&modelId,const std::string&emotionId,int db,size_t,const std::string&name,bool previewTest){
    if(modelId!=current.model.id||emotionId!=selection.active())return;
    actions.idleEngine=this;actions.idleDb=db;actions.idleName=name;actions.idleForced=previewTest;
}
void Engine::resetPreviewTests(){selection.clear();layerPlayer.bind(Model{},current.model);}
std::string Engine::activeEmotion(){return selection.active();}
std::set<std::string> Engine::activeLayers(){std::set<std::string> ids;for(auto &v:layerPlayer.visible())ids.insert(current.model.layers[v.index].id);return ids;}
Engine::Preview Engine::preview(const std::string& solo){
    Preview p;p.frame.db=testDb.load();p.textures=imageFiles(current.model).size();
    auto active=resolveProfile(current.model,selection.active());p.frame.emotionId=selection.active();
    for(size_t i=0;i<active.levels.size();++i)if(p.frame.db>=active.levels[i].db)p.frame.level=i;
    p.image.load(current.dir+"/"+QString::fromStdString(active.levels[p.frame.level].image));
    layerPlayer.updateContext(current.model,selection.active(),active.levels[p.frame.level].db);
    for(auto &v:layerPlayer.visible()){
        auto pose=layerPlayer.world(current.model,v);auto &l=current.model.layers[v.index];
        if(!solo.empty()&&solo!=l.id)continue;
        p.layers.push_back({QImage(current.dir+"/"+QString::fromStdString(v.image)),pose.x,pose.y,pose.scale,pose.angle,l.behind,true,true,true,l.id});
    }
    return p;
}
}
int main(int argc,char **argv){
    using namespace mizer;
    QApplication app(argc,argv);app.setStyle("Fusion");app.setFont(QFont("DejaVu Sans",10));
    QTemporaryDir temp;if(!temp.isValid())return 1;
    Store store(temp.path());
    for(int n=1;n<=2;++n){
        auto m=store.create(QString("Модель 0%1").arg(n));
        m.levels={{-60},{-40},{-30},{-20},{-12}};
        QStringList labels{"Тишина","Тихая речь","Речь","","Крик"};
        for(int j=0;j<5;++j){
            QImage img(512,512,QImage::Format_ARGB32_Premultiplied);img.fill(Qt::transparent);
            QPainter p(&img);p.setRenderHint(QPainter::Antialiasing);p.setPen(Qt::NoPen);
            p.setBrush(QColor(n==1?"#5377ac":"#7c629c"));p.drawRoundedRect(102,339,308,264,122,122);
            p.setBrush(QColor(n==1?"#a4cfe3":"#d7b6da"));p.drawRoundedRect(90,117,332,258,110,110);
            p.drawEllipse(101,70,91,120);p.drawEllipse(320,70,91,120);
            p.setBrush(QColor("#243445"));p.drawRoundedRect(119,172,274,146,71,71);
            p.setBrush(QColor("#9df1dc"));for(int x:{183,301})p.drawRoundedRect(x,213,27,50,13,13);
            p.drawEllipse(241,265-j*3,30,6+j*7);
            p.setBrush(QColor("#d4ecf3"));p.drawRoundedRect(207,414,98,15,7,7);p.end();
            auto path=temp.filePath("sample.png");if(!img.save(path))return 2;
            m.levels[j].image=store.importPng(m,path);if(m.levels[j].image.empty())return 3;
            m.levels[j].label=labels[j].toStdString();
        }
        QStringList names{"Антенна","Наушники","Ободок","Воротник","Шарф","Подвеска","Значок"};
        for(int k=0;k<names.size();++k){
            Layer l;l.id="piece"+std::to_string(k);l.name=names[k].toStdString();l.enabled=k==0||k==3||k==6;l.part=k<6;l.quickAccess=n==1&&k==6;
            l.group=k<3?"Головной убор":k<6?"Одежда":"Аксессуары";l.exclusive=k<6;
            QImage sprite(512,512,QImage::Format_ARGB32_Premultiplied);sprite.fill(Qt::transparent);
            QPainter brush(&sprite);brush.setRenderHint(QPainter::Antialiasing);
            brush.setPen(QPen(QColor("#293956"),8,Qt::SolidLine,Qt::RoundCap));brush.setBrush(QColor("#ffb66b"));
            if(k==0){brush.drawLine(256,134,256,68);brush.drawEllipse(233,33,46,46);brush.setPen(Qt::NoPen);brush.setBrush(Qt::white);brush.drawEllipse(244,44,11,11);}
            if(k==1){brush.drawRoundedRect(58,191,53,110,24,24);brush.drawRoundedRect(401,191,53,110,24,24);}
            if(k==2)brush.drawRoundedRect(103,141,306,24,10,10);
            if(k==3){brush.setBrush(QColor("#5fc4b4"));brush.drawRoundedRect(130,354,252,48,22,22);}
            if(k==4){brush.setBrush(QColor("#c56377"));brush.drawRoundedRect(266,395,52,118,10,10);brush.drawRoundedRect(105,355,302,62,28,28);}
            if(k==5){brush.drawLine(169,370,256,431);brush.drawLine(343,370,256,431);brush.drawEllipse(231,413,50,50);}
            if(k==6)brush.drawEllipse(318,425,40,40);
            brush.end();auto path=temp.filePath("item.png");if(!sprite.save(path))return 25;
            l.image=store.importPng(m,path);if(k==0){l.animation={{l.image,.12},{l.image,.12}};l.animation[1].offset.x=8;}
            if(k==6){LayerIdle event;event.image=l.image;event.name="Проверка значка";event.enabled=false;event.reveal=true;l.events.push_back(event);}
            m.layers.push_back(l);
        }
        Idle idle;idle.name="Проверка моргания";idle.image=m.levels[0].image;idle.enabled=false;idle.button=false;m.levels[2].idle.push_back(idle);
        Submodel em;em.id="happy";em.name="Радость";syncMarkers(m,em);m.submodels.push_back(em);
        if(n==1)m.looks["Demo"]={"piece0","piece3","piece6"};
        else for(int i=0;i<40;++i){
            Layer extra;extra.id="extra"+std::to_string(i);extra.name="Construction layer "+std::to_string(i);
            extra.image=m.layers.front().image;m.layers.push_back(extra);
        }
        if(!store.save(m))return 4;
        if(n==2){
            // Simulate a model saved by the previous version: the optional key did not exist.
            QFile file(store.directory(m)+"/model.json");if(!file.open(QIODevice::ReadOnly))return 92;
            auto json=QJsonDocument::fromJson(file.readAll()).object();file.close();
            QJsonArray layers;for(auto v:json["layers"].toArray()){auto item=v.toObject();item.remove("quickAccess");layers.append(item);}
            json["layers"]=layers;
            if(!file.open(QIODevice::WriteOnly|QIODevice::Truncate))return 92;
            if(file.write(QJsonDocument(json).toJson())<0)return 92;
        }
        if(n==1)store.saveActive(m.id);
    }
    // A mock OBS source catches any preview action that accidentally reaches a live source.
    auto baseline=store.loadAll();
    auto fixtureIt=std::find_if(baseline.begin(),baseline.end(),[&](const auto &model){return model.id==store.active();});
    if(fixtureIt==baseline.end())return 41;
    const auto initial=*fixtureIt;
    auto source=std::make_shared<Output>();source->uuid="qa-source";source->model=initial.id;source->name="QA OBS source";
    source->player->setModel(initial,store.directory(initial)+"/Images");
    auto other=std::find_if(baseline.begin(),baseline.end(),[&](const auto &m){return m.id!=initial.id;});
    if(other==baseline.end()||other->layers.size()!=47||std::any_of(other->layers.begin(),other->layers.end(),[](const Layer &l){return l.quickAccess;}))return 93;
    if(!initial.layers.back().quickAccess||initial.looks.at("Demo")!=std::set<std::string>{"piece0","piece3","piece6"})return 94;
    auto secondSource=std::make_shared<Output>();secondSource->uuid="qa-source-legacy";secondSource->model=other->id;secondSource->name="QA legacy source";
    secondSource->player->setModel(*other,store.directory(*other)+"/Images");
    {std::lock_guard guard(outputs.lock);outputs.sources.push_back(source);outputs.sources.push_back(secondSource);}
    Engine engine;Window window(engine,store,nullptr);window.resize(1460,850);window.show();
    const auto flush=[](){QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);QApplication::processEvents();};
    flush();
    auto *slider=window.findChild<QSlider*>("simulation");if(!slider)return 5;
    slider->setValue(-30);
    std::unique_ptr<QWidget> dock(window.createEmotionDock());dock->show();
    QTimer::singleShot(550,&window,[&]{
        auto check=[&](bool ok,int code,const char *message){if(!ok){qCritical()<<"editor-capture"<<code<<message;app.exit(code);}return ok;};
        auto visibleButton=[&](const QString &text,QWidget *root=nullptr)->QPushButton*{
            auto *parent=root?root:&window;
            for(auto *b:parent->findChildren<QPushButton*>())if(b->isVisible()&&b->text()==text)return b;
            return nullptr;
        };
        auto visibleNamed=[&](const QString &id,QWidget *root=nullptr)->QPushButton*{
            auto *parent=root?root:&window;
            for(auto *b:parent->findChildren<QPushButton*>(id))if(b->isVisible())return b;
            return nullptr;
        };
        auto visibleCount=[&](const QString &name){int n=0;for(auto *b:window.findChildren<QPushButton*>(name))if(b->isVisible())++n;return n;};
        auto *tabs=window.findChild<QTabBar*>("workspace");
        auto *lib=window.findChild<QPushButton*>("libraryToggle");
        auto *save=window.findChild<QPushButton*>("saveDraft");
        auto *nav=window.findChild<QTabBar*>("navigation");
        auto *manage=window.findChild<QPushButton*>("manageEmotions");
        auto *strip=window.findChild<QTabBar*>("emotionStrip");
        auto *gallery=window.findChild<QScrollArea*>("gallery");
        auto *inspector=window.findChild<QScrollArea*>("inspector");
        auto *library=window.findChild<QListWidget*>("modelLibrary");
        if(!check(tabs&&tabs->count()==3&&lib&&save&&nav&&manage&&strip&&gallery&&inspector&&library,26,"workspace widgets"))return;
        if(!check(tabs->currentIndex()==0&&strip->count()==2&&strip->tabText(0)=="★ Основная модель"&&!manage->isVisible(),16,"single expression strip on test page"))return;
        if(!check(engine.testDb.load()==-30&&!engine.preview().image.isNull(),6,"simulation slider"))return;
        std::map<int,QString> colors;std::set<QString> unique;
        for(int db=-60;db<=0;++db){
            slider->setValue(db);
            const auto color=slider->property("volumeColor").toString();
            colors[db]=color;unique.insert(color);
            if(!check(QColor(color).isValid()&&slider->styleSheet().contains(color),90,"per-dB slider color"))return;
        }
        if(!check(unique.size()==61&&colors[-60]=="#76a9fa"&&colors[0]=="#f2798a",91,"unique gradient endpoints"))return;
        slider->setValue(-30);
        auto *dockLook=visibleNamed("dockLook",dock.get());
        auto *dockItem=visibleNamed("dockQuickObject",dock.get());
        if(!check(dockLook&&dockLook->text()=="Demo"&&dockItem&&dockItem->text()=="Значок"&&
            dock->findChildren<QPushButton*>("dockLook").size()==1&&dock->findChildren<QPushButton*>("dockQuickObject").size()==1&&
            visibleButton("Аксессуары и образы",dock.get()),22,"dock shows saved looks and opt-in items only"))return;
        const auto initialOtherOutfit=secondSource->player->outfit();
        dockItem->click();flush();
        if(!check(!source->player->outfit().count("piece6")&&secondSource->player->outfit()==initialOtherOutfit,95,"dock item affects only opt-in models"))return;
        dockLook->click();flush();
        if(!check(source->player->outfit()==initial.looks.at("Demo")&&secondSource->player->outfit()==initialOtherOutfit&&!save->text().contains('*'),96,"dock look composition preserved"))return;
        auto *target=dock->findChild<QComboBox*>("dockTarget");
        if(!check(target&&target->findData(QString("qa-source-legacy"))>0,97,"dock source selector"))return;
        target->setCurrentIndex(target->findData(QString("qa-source-legacy")));flush();
        if(!check(!visibleNamed("dockQuickObject",dock.get())&&!visibleNamed("dockLook",dock.get())&&
            dock->findChild<QLabel*>("dockEmptyLooks"),98,"large legacy model lacks unwanted controls"))return;
        target->setCurrentIndex(0);flush();
        dock->resize(350,600);flush();
        if(!check(dock->grab().save("qa-dock-ru-350x600-context.png"),99,"compact dock screenshot"))return;
        dock->hide();
        lib->click();lib->click();flush();
        auto openQuick=[&](const QString &id){
            if(auto *b=visibleNamed("testFold_"+id,inspector)){
                if(!b->isChecked())b->click();return b->isChecked();
            }
            return false;
        };
        for(const auto &id:{QString("layers"),QString("animations"),QString("looks")}){
            auto *b=visibleNamed("testFold_"+id,inspector);
            if(!check(b&&!b->isChecked(),70,"quick groups should be collapsed by default"))return;
        }
        if(!check(openQuick("layers"),63,"expand quick layers"))return;
        flush();
        const int cleanCount=visibleCount("testLayer_piece6");
        if(!check(cleanCount==1&&inspector->isVisible()&&!nav->isVisible(),31,"one opt-in test control"))return;
        for(int i=0;i<6;++i)if(!check(!visibleNamed("testLayer_piece"+QString::number(i),inspector),100,"construction layer leaked into preview"))return;
        for(auto *edit:inspector->findChildren<QLineEdit*>())if(!check(!edit->isVisible()||edit->isReadOnly(),42,"test page contains editable fields"))return;
        for(auto *field:inspector->findChildren<QDoubleSpinBox*>())if(!check(!field->isVisible(),43,"test page contains placement controls"))return;
        for(const auto &caption:{QString("Редактор кадров"),QString("Переместить на холсте"),QString("Групповая правка"),QString("Удалить слой")})
            if(!check(!visibleButton(caption),44,"configuration action duplicated in preview"))return;
        auto outputLook=source->player->outfit();
        auto *layer=visibleNamed("testLayer_piece6",inspector);
        if(!check(layer!=nullptr,32,"layer test control"))return;
        layer->click();flush();
        if(!check(!engine.activeLayers().count("piece6")&&source->player->outfit()==outputLook&&!save->text().contains('*'),45,"test visibility leaked to scene/draft"))return;
        layer=visibleNamed("testLayer_piece6",inspector);if(!check(layer,46,"test control disappears"))return;
        layer->click();flush();
        if(!check(engine.activeLayers().count("piece6")&&source->player->outfit()==outputLook&&!save->text().contains('*'),47,"test visibility restore"))return;
        // Switch an emotion via the shared strip, with no duplicate list or modification to the scene.
        strip->setCurrentIndex(1);flush();
        if(!check(engine.activeEmotion()=="happy"&&source->player->activeEmotion().empty()&&!save->text().contains('*'),48,"test emotion isolation"))return;
        strip->setCurrentIndex(0);flush();
        auto image=window.grab().toImage();
        if(!check(image.width()>=1200&&image.save("editor-2.4.png"),7,"preview screenshot"))return;
        if(!check(openQuick("looks"),64,"expand quick looks"))return;
        flush();
        if(!check(!visibleNamed("testCombinations",inspector)&&!gallery->isVisible(),49,"unsaved combinations must stay in look editor"))return;
        tabs->setCurrentIndex(1);flush();
        if(!check(!gallery->isVisible()&&!inspector->isVisible()&&engine.outfit()==outputLook&&nav->isVisible()&&!save->text().contains('*'),78,"settings retained preview overrides"))return;
        tabs->setCurrentIndex(0);flush();
        if(!check(!gallery->isVisible()&&inspector->isVisible()&&strip->isVisible(),79,"return to normal preview failed"))return;
        // A preview-only saved look restores the initial configuration, without making it a draft change.
        QPushButton *look=nullptr;
        for(auto *b:inspector->findChildren<QPushButton*>())if(b->isVisible()&&b->text().contains("Demo")){look=b;break;}
        if(!check(look,50,"preview look missing"))return;
        look->click();flush();
        if(!check(engine.activeLayers().count("piece0")&&engine.activeLayers().count("piece6")&&source->player->outfit()==outputLook&&!save->text().contains('*'),30,"look test isolation"))return;
        // Automatic-only IDLE and the layer event must both be testable without touching OBS.
        if(!check(openQuick("animations"),65,"expand quick animations"))return;
        flush();
        auto *idle=visibleNamed("testIdle_-30_0",inspector);if(!check(idle,51,"automatic-only idle not testable"))return;
        idle->click();flush();
        if(!check(actions.idleEngine==&engine&&actions.idleForced&&actions.idleDb==-30&&actions.idleName=="Проверка моргания"&&!save->text().contains('*'),52,"idle test did not use isolated player"))return;
        auto *event=visibleNamed("testEvent_piece6_0",inspector);if(!check(event,53,"layer event not testable"))return;
        event->click();flush();
        if(!check(actions.eventEngine==&engine&&actions.eventId=="piece6"&&actions.eventIndex==0&&!save->text().contains('*'),54,"layer event not isolated"))return;
        auto *reset=visibleNamed("testReset",inspector);if(!check(reset,68,"reset test missing"))return;
        reset->click();flush();
        if(!check(engine.testDb.load()==-60&&engine.outfit()==outputLook&&source->player->outfit()==outputLook&&!save->text().contains('*'),69,"reset must restore preview only"))return;
        slider->setValue(-30);flush();
        const auto savedInitial=store.loadAll();
        const auto savedModel=std::find_if(savedInitial.begin(),savedInitial.end(),[&](const auto &m){return m.id==initial.id;});
        if(!check(savedModel!=savedInitial.end()&&store.equivalent(initial,*savedModel),55,"preview wrote model storage"))return;
        tabs->setCurrentIndex(1);flush();
        if(!check(nav->isVisible()&&nav->count()==5&&manage->isVisible()&&!inspector->isVisible(),10,"model settings separation"))return;
        if(!check(library->count()==2,8,"model library"))return;
        for(int row=0;row<library->count();++row){
            const auto name=library->item(row)->text();
            if(!check(name=="Модель 01"||name=="Модель 02",9,"unexpected library row"))return;
        }
        // Selecting settings sections does not affect the test volume.
        for(int i=4;i>=0;--i){nav->setCurrentIndex(i);flush();if(!check(engine.testDb.load()==-30,11,"settings navigation changed simulated volume"))return;}
        manage->click();strip->setCurrentIndex(1);flush();
        if(!check(manage->isChecked()&&engine.testDb.load()==-30,17,"emotion management state"))return;
        strip->setCurrentIndex(0);manage->click();flush();
        nav->setCurrentIndex(3);flush();
        auto foldButton=[&](const QString &key)->QPushButton*{
            for(auto *b:window.findChildren<QPushButton*>("foldToggle"))if(b->isVisible()&&b->property("itemKey").toString().endsWith(key))return b;
            return nullptr;
        };
        auto *fold=foldButton("/layer/piece0");
        if(!check(fold&&!fold->isChecked(),14,"new model part should be collapsed"))return;
        fold->click();nav->setCurrentIndex(2);nav->setCurrentIndex(3);flush();
        fold=foldButton("/layer/piece0");
        if(!check(fold&&fold->isChecked(),15,"part expansion state not persisted"))return;
        nav->setCurrentIndex(2);flush();
        fold=foldButton("/layer/piece6");
        if(!check(fold&&!fold->isChecked(),56,"accessory initially collapsed"))return;
        fold->click();flush();
        if(!check(!visibleNamed("layerLoopFrames")&&!visibleButton("Редактор кадров события")&&!visibleButton("Редактор кадров"),57,"frame editor visible at object root"))return;
        if(!check(!visibleButton("Переместить на холсте"),71,"placement action visible at object root"))return;
        for(auto *field:window.findChildren<QDoubleSpinBox*>())if(!check(!field->isVisible(),72,"placement fields visible at object root"))return;
        for(const auto &section:{QString("layerPlacement"),QString("layerActivation"),QString("layerGroup"),QString("layerMarkers"),QString("layerAnimation")}){
            auto *nested=foldButton("/"+section+"/piece6");
            if(!check(nested&&!nested->isChecked(),73,"object sections must be independently folded initially"))return;
        }
        auto *activationFold=foldButton("/layerActivation/piece6");activationFold->click();flush();
        auto *access=window.findChild<QCheckBox*>("quickAccess_piece6");
        if(!check(access&&access->isVisible()&&access->isChecked()&&!access->toolTip().isEmpty(),101,"quick actions opt-in settings"))return;
        const auto accessOutfit=source->player->outfit();
        const auto bindsBeforeAccess=actions.modelBinds;
        access->click();flush();
        if(!check(dock->findChildren<QPushButton*>("dockQuickObject").empty()&&save->text().contains('*')&&
            source->player->outfit()==accessOutfit&&actions.modelBinds==bindsBeforeAccess,102,"disabling quick access must not change visibility"))return;
        access->click();flush();
        if(!check(dock->findChildren<QPushButton*>("dockQuickObject").size()==1&&!save->text().contains('*')&&
            source->player->outfit()==accessOutfit&&actions.modelBinds==bindsBeforeAccess,103,"opt-in restores button but not draft changes"))return;
        activationFold->click();flush();
        // Parent layer media is edited only inside its animation subtree.
        auto *animationFold=foldButton("/layerAnimation/piece6");
        if(!check(animationFold&&!animationFold->isChecked(),58,"missing collapsed layer animation subtree"))return;
        animationFold->click();flush();
        if(!check(visibleNamed("layerLoopFrames")&&!visibleButton("Редактор кадров события"),59,"loop editor should be reachable; event frames remain folded"))return;
        auto *eventFold=foldButton("/event/piece6/0");if(!check(eventFold&&!eventFold->isChecked(),66,"nested event collapsed"))return;
        eventFold->click();flush();
        if(!check(visibleButton("Редактор кадров события"),67,"event editor unreachable"))return;
        eventFold->click();animationFold->click();flush();
        for(auto *b:window.findChildren<QPushButton*>("foldToggle"))
            if(b->isVisible()&&!b->isChecked()&&!check(b->height()<=b->sizeHint().height()*2&&b->parentWidget()->height()<=b->parentWidget()->sizeHint().height()*2,75,"collapsed section inflated vertically"))return;
        if(!check(animationFold->mapTo(&window,QPoint()).y()+animationFold->height()<window.height(),80,"collapsed animation title hidden below viewport"))return;
        if(!check(window.grab().save("settings-2.4.png"),60,"settings screenshot"))return;
        auto *allLevels=window.findChild<QPushButton*>("allLayerMarks");
        if(!check(allLevels&&allLevels->isVisible(),81,"all-level scope missing"))return;
        allLevels->click();flush();
        auto *placementFold=foldButton("/layerPlacement/piece6");
        if(!check(placementFold&&!placementFold->isChecked(),74,"placement subtree not folded"))return;
        placementFold->click();flush();
        auto *move=visibleButton("Переместить на холсте");
        if(!check(move,61,"placement control missing from settings"))return;
        move->click();flush();
        PreviewWidget *canvas=nullptr;
        for(auto *w:window.findChildren<QWidget*>())if(auto *view=dynamic_cast<PreviewWidget*>(w))canvas=view;
        if(!check(canvas,35,"canvas missing"))return;
        QKeyEvent right(QEvent::KeyPress,Qt::Key_Right,Qt::NoModifier);
        QApplication::sendEvent(canvas,&right);flush();
        if(!check(save->text().contains('*'),62,"canvas edit did not set draft dirty"))return;
        save->click();flush();
        auto moved=[&]{for(const auto &v:engine.preview().layers)if(v.id=="piece6")return v.x==1;return false;};
        if(!check(moved(),36,"common layer placement not saved"))return;
        int current=library->currentRow();library->setCurrentRow(1-current);flush();library->setCurrentRow(current);flush();
        if(!check(moved(),37,"placement lost after model reload"))return;
        auto saved=store.loadAll();auto active=store.active();
        auto found=std::find_if(saved.begin(),saved.end(),[&](auto &m){return m.id==active;});
        if(!check(found!=saved.end()&&found->layers.back().x==1&&found->layers.back().quickAccess&&found->looks==initial.looks&&found->submodels.size()==1,38,"saved model structure changed"))return;
        // Existing missing-file save guard and marker ordering must survive the UI refactor.
        auto file=store.imagePath(*found,found->layers.back().image);
        if(!check(QFile::rename(file,file+".bak"),39,"fixture rename"))return;
        bool warned=false;
        QTimer::singleShot(0,&window,[&]{if(auto *box=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())){warned=true;box->reject();}});
        save->click();
        if(!check(warned&&QFile::rename(file+".bak",file)&&engine.preview().layers.size()==3,40,"missing media warning"))return;
        nav->setCurrentIndex(0);flush();
        MeterWidget *meter=nullptr;for(auto *w:window.findChildren<QWidget*>())if(auto *m=dynamic_cast<MeterWidget*>(w))meter=m;
        if(!check(meter,12,"meter missing"))return;
        meter->moveMark(2,-20);
        const auto updated=engine.preview();
        if(!check(updated.frame.db==-20&&updated.frame.level==3,13,"moving a marker"))return;
        meter->moveMark(3,-30);flush();
        // Visit actual UI sections in both languages, then exercise every current help control.
        auto verifyTips=[&](Window &w){
            auto *work=w.findChild<QTabBar*>("workspace");auto *navigation=w.findChild<QTabBar*>("navigation");
            auto *expressions=w.findChild<QTabBar*>("emotionStrip");auto *plugin=w.findChild<QTabBar*>("pluginNavigation");
            if(!work||!navigation||!expressions||!plugin||plugin->count()!=2||expressions->tabText(0)!=T("★ Основная модель","★ Base model"))return false;
            std::set<QString> descriptions;bool import=false,exported=false,updates=false;
            auto inspect=[&]{
                flush();
                for(auto *scroll:w.findChildren<QScrollArea*>()){
                    if(scroll->isVisible()&&scroll->horizontalScrollBar()->maximum()>0){
                        qWarning()<<"Horizontal scroll required at"<<w.size()<<"workspace"<<work->currentIndex()
                                  <<"settings"<<navigation->currentIndex()<<"overflow"<<scroll->horizontalScrollBar()->maximum();
                        return false;
                    }
                }
                for(auto *b:w.findChildren<QPushButton*>()){
                    import|=b->text()==T("Импорт модели","Import model");exported|=b->text()==T("Экспорт модели","Export model");
                    updates|=b->text()==T("Проверить обновления","Check for updates");
                }
                for(auto *tip:w.findChildren<QLabel*>("instantHelp")){
                    if(!tip->isVisible())continue;
                    const QString desc=tip->accessibleDescription();if(desc.trimmed().isEmpty())return false;
                    QEnterEvent enter(QPointF(2,2),QPointF(2,2),QPointF(20,20));
                    QApplication::sendEvent(tip,&enter);
                    auto *popup=tip->findChild<QLabel*>("helpPopup");
                    if(!popup||!popup->isVisible()||popup->text()!=desc||popup->height()<popup->fontMetrics().height()+18)return false;
                    auto bounds=popup->fontMetrics().boundingRect(QRect(0,0,popup->width()-28,10000),Qt::TextWordWrap|Qt::AlignLeft,popup->text());
                    if(popup->height()<bounds.height()+18)return false;
                    QEvent leave(QEvent::Leave);QApplication::sendEvent(tip,&leave);
                    if(popup->isVisible())return false;
                    if(tip->focusPolicy()==Qt::NoFocus)return false;
                    QFocusEvent focus(QEvent::FocusIn,Qt::TabFocusReason);QApplication::sendEvent(tip,&focus);
                    if(!popup->isVisible())return false;
                    QKeyEvent esc(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);QApplication::sendEvent(tip,&esc);
                    if(popup->isVisible())return false;
                    QFocusEvent blur(QEvent::FocusOut,Qt::TabFocusReason);QApplication::sendEvent(tip,&blur);
                    descriptions.insert(desc);
                }
                return true;
            };
            auto openFold=[&](const QString &key){
                for(auto *b:w.findChildren<QPushButton*>("foldToggle"))if(b->isVisible()&&b->property("itemKey").toString().endsWith(key)){
                    if(!b->isChecked())b->click();flush();return b;
                }
                return static_cast<QPushButton*>(nullptr);
            };
            work->setCurrentIndex(0);flush();
            if(!inspect())return false;
            auto *testSlider=w.findChild<QSlider*>("simulation");if(!testSlider||testSlider->toolTip().isEmpty())return false;
            testSlider->setValue(-30);flush();
            const auto suffix=QString("%1-%2x%3-context.png").arg(englishUi?"en":"ru").arg(w.width()).arg(w.height());
            if(!w.grab().save("qa-volume-preview-"+suffix))return false;
            work->setCurrentIndex(1);flush();
            navigation->setCurrentIndex(0);flush();
            int markerCount=0;
            for(auto *b:w.findChildren<QPushButton*>("voiceLevel"))if(b->isVisible()){
                const int db=b->property("volumeDb").toInt();
                if(!colors.count(db)||b->property("volumeColor").toString()!=colors.at(db)||!b->styleSheet().contains(colors.at(db))||b->toolTip().isEmpty())return false;
                ++markerCount;
            }
            if(markerCount<2)return false;
            auto *scale=w.findChild<QPushButton*>("toggleScale");MeterWidget *meter=nullptr;for(auto *child:w.findChildren<QWidget*>())if(auto *m=dynamic_cast<MeterWidget*>(child)){meter=m;break;}
            if(!scale||!meter)return false;
            if(meter->isHidden())scale->click();flush();
            if(!meter->isVisible()||!w.grab().save("qa-volume-markers-"+suffix)||!inspect())return false;
            scale->click();flush();
            auto *management=w.findChild<QPushButton*>("manageEmotions");
            if(!management||!management->isVisible())return false;
            if(!management->isChecked())management->click();flush();
            if(!inspect())return false;
            management->click();flush();
            for(int i=0;i<navigation->count();++i){
                navigation->setCurrentIndex(i);flush();
                if(!inspect())return false;
                if(i==0){
                    auto *variant=static_cast<QPushButton*>(nullptr);
                    for(auto *b:w.findChildren<QPushButton*>("foldToggle"))if(b->isVisible()&&b->property("itemKey").toString().contains("/variants/")){variant=b;break;}
                    if(variant&&!variant->isChecked())variant->click();
                    if(!inspect())return false;
                    // IDLE settings are on a deeper tab, which must also expose its help.
                    bool visitedIdle=false;
                    for(auto *subtabs:w.findChildren<QTabWidget*>())if(subtabs->isVisible()&&subtabs->count()==3&&subtabs->tabText(1)==T("IDLE и реакции","Idle and reactions")){
                        subtabs->setCurrentIndex(1);visitedIdle=true;flush();break;
                    }
                    if(!visitedIdle||!inspect())return false;
                }
                if(i==2||i==3){
                    const QString id=i==2?"piece6":"piece0";
                    auto *layerCard=openFold("/layer/"+id);if(!layerCard||!inspect())return false;
                    for(const auto &section:{QString("layerPlacement"),QString("layerActivation"),QString("layerGroup"),QString("layerMarkers"),QString("layerAnimation")}){
                        auto *nested=openFold("/"+section+"/"+id);
                        if(!nested||!inspect())return false;
                        if(section=="layerAnimation"&&i==2){
                            auto *event=openFold("/event/piece6/0");
                            if(!event||!inspect())return false;
                            event->click();
                        }
                        nested->click();flush();
                    }
                    layerCard->click();flush();
                    if(i==2){
                        // Capture the actual state + all-level placement inspector at
                        // both QA sizes. Reacquire widgets after changing the scope.
                        expressions->setCurrentIndex(1);flush();
                        auto *all=w.findChild<QPushButton*>("allLayerMarks");
                        if(!all||!all->isVisible())return false;
                        all->click();flush();
                        if(!openFold("/layer/"+id)||!openFold("/layerMarkers/"+id)||!inspect())return false;
                        QLabel *scope=nullptr;
                        for(auto *label:w.findChildren<QLabel*>("objectEditScope"))
                            if(label->isVisible()){scope=label;break;}
                        if(!scope||!scope->text().contains(T("Все метки","All levels")))return false;
                        for(auto *scroll:w.findChildren<QScrollArea*>())
                            if(scroll->isVisible()&&scroll->isAncestorOf(scope)){
                                scroll->ensureWidgetVisible(scope,0,8);
                                if(scroll->widget())scroll->verticalScrollBar()->setValue(std::max(0,scope->mapTo(scroll->widget(),QPoint()).y()-12));
                                break;
                            }
                        flush();
                        const auto file=QString("qa-%1-%2x%3-context.png").arg(englishUi?"en":"ru").arg(w.width()).arg(w.height());
                        if(!w.grab().save(file))return false;
                        expressions->setCurrentIndex(0);flush();
                        if(auto *card=openFold("/layer/"+id))card->click();
                        flush();
                    }
                }
            }
            work->setCurrentIndex(2);plugin->setCurrentIndex(0);if(!inspect())return false;
            if(expressions->isVisible()||navigation->isVisible()||!plugin->isVisible())return false;
            plugin->setCurrentIndex(1);flush();
            if(!inspect()||!import||!exported||!updates||descriptions.size()<12)return false;
            plugin->setCurrentIndex(0);
            return true;
        };
        window.resize(1460,850);flush();
        if(!check(window.size()==QSize(1460,850)&&verifyTips(window),82,"Russian help/section navigation at 1460x850"))return;
        window.resize(1280,720);flush();
        if(!check(window.size()==QSize(1280,720)&&verifyTips(window),18,"Russian help/section navigation at 1280x720"))return;
        englishUi=true;
        {Engine second;Window english(second,store,nullptr);english.resize(1460,850);english.show();flush();
            std::unique_ptr<QWidget> enDock(english.createEmotionDock());enDock->resize(350,600);enDock->show();flush();
            if(!check(visibleButton("Accessories & looks",enDock.get())&&enDock->findChildren<QPushButton*>("dockQuickObject").size()==1&&
                enDock->grab().save("qa-dock-en-350x600-context.png"),104,"English compact dock screenshot")){englishUi=false;return;}
            enDock->hide();
            if(!check(english.size()==QSize(1460,850)&&verifyTips(english),83,"English help/section navigation at 1460x850")){englishUi=false;return;}
            english.resize(1280,720);flush();
            if(!check(english.size()==QSize(1280,720)&&verifyTips(english),19,"English help/section navigation at 1280x720")){englishUi=false;return;}}
        englishUi=false;
        tabs->setCurrentIndex(1);nav->setCurrentIndex(4);flush();
        bool tried=false,combinationCaptured=false;
        const auto beforeLookEdit=engine.outfit(),beforeLiveLook=source->player->outfit();
        for(auto *b:window.findChildren<QPushButton*>())if(b->isVisible()&&b->text()=="Образы"){
            QTimer::singleShot(0,&window,[&]{
                if(auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget())){
                    auto *combinations=dialog->findChild<QPushButton*>("lookCombinations");
                    if(combinations){
                        QTimer::singleShot(0,dialog,[&]{
                            if(auto *galleryDialog=qobject_cast<QDialog*>(QApplication::activeModalWidget())){
                                auto tiles=galleryDialog->findChildren<QPushButton*>("combination");
                                if(tiles.size()==9){
                                    combinationCaptured=galleryDialog->grab().save("combinations-2.4.png");
                                    tiles.at(4)->click();return;
                                }
                                galleryDialog->reject();
                            }
                        });
                        combinations->click();
                        tried=engine.outfit().count("piece1")&&source->player->outfit()==beforeLiveLook;
                    }
                    dialog->reject();
                }
            });
            b->click();break;
        }
        if(!check(tried&&combinationCaptured&&engine.outfit()==beforeLookEdit&&source->player->outfit()==beforeLiveLook&&
            !save->text().contains('*')&&engine.preview().layers.size()==3,23,"combination editor cancel and live isolation"))return;
        auto fixture=store.loadAll().front();
        auto &arm=fixture.layers.front();arm.x=120;
        bool checked=false;
        QTimer::singleShot(0,&window,[&]{
            auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if(!dialog){app.exit(20);return;}
            auto *toggle=dialog->findChild<QCheckBox*>("showModel");
            auto *canvas=dialog->findChild<QLabel*>("frameCanvas");
            if(toggle&&canvas&&toggle->isChecked()){
                const auto composed=canvas->pixmap().toImage();toggle->click();
                const auto isolated=canvas->pixmap().toImage();toggle->click();
                checked=!isolated.isNull()&&isolated!=composed&&canvas->pixmap().toImage()==composed;
            }
            dialog->reject();
        });
        editAnimation(&window,store,fixture,arm.animation,arm.image,false,&arm,-30);
        if(!check(checked,21,"frame editor solo toggle"))return;
        app.exit(0);
    });
    return app.exec();
}
