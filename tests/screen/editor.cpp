// SPDX-License-Identifier: GPL-2.0-or-later
#include "../../src/window.hpp"
#include <QApplication>
#include <QDialog>
#include <QEnterEvent>
#include "../../src/animation_dialog.hpp"
#include "../../src/i18n.hpp"
#include <QTemporaryDir>
#include <QPainter>
#include <QTimer>
#include <QDir>
#include <QFile>
#include <QTabBar>
#include <QImageReader>
#include <QDebug>
#include <QSlider>
#include <QKeyEvent>
#include <QMessageBox>
namespace mizer {
// Only OBS services are replaced. Widgets, model storage and rendering of the window are production code.
Hotkeys::Hotkeys(Engine &e):engine(e){}
Hotkeys::~Hotkeys()=default;
void Hotkeys::sync(const std::vector<Model>&){}
Engine::Engine()=default;
Engine::~Engine()=default;
void Engine::setModel(Model m,QString dir){layerPlayer.bind(current.model,m);current={m,dir,1};}
void Engine::reconnectAudio(){}
void Engine::clearEmotion(){}
void Engine::triggerEmotion(const std::string&,const std::string&){}
void Engine::holdSubmodel(const std::string&,const std::string&,bool){}
std::set<std::string> Engine::outfit(){return layerPlayer.outfit(current.model);}
void Engine::wear(const std::string&,const std::set<std::string>& ids){layerPlayer.wear(current.model,ids);}
void Engine::toggleLayer(const std::string&,const std::string&){}
bool Engine::playEvent(const std::string&,const std::string &id,size_t j){return layerPlayer.playEvent(current.model,id,j);}
void Engine::triggerIdle(const std::string&,const std::string&,int,size_t,const std::string&){}
std::string Engine::activeEmotion(){return {};}
std::set<std::string> Engine::activeLayers(){std::set<std::string> ids;for(auto &v:layerPlayer.visible())ids.insert(current.model.layers[v.index].id);return ids;}
Engine::Preview Engine::preview(const std::string&){
    Preview p;p.frame.db=testDb.load();p.textures=imageFiles(current.model).size();
    for(size_t i=0;i<current.model.levels.size();++i)if(p.frame.db>=current.model.levels[i].db)p.frame.level=i;
    p.image.load(current.dir+"/"+QString::fromStdString(current.model.levels[p.frame.level].image));
    for(auto &v:layerPlayer.visible()){
        auto pose=layerPlayer.world(current.model,v);auto &l=current.model.layers[v.index];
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
            Layer l;l.id="piece"+std::to_string(k);l.name=names[k].toStdString();l.enabled=k==0||k==3||k==6;l.part=k<6;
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
            m.layers.push_back(l);
        }
        Submodel em;em.id="happy";em.name="Радость";syncMarkers(m,em);m.submodels.push_back(em);
        m.looks["Demo"]={"piece0","piece3","piece6"};
        if(!store.save(m))return 4;
        if(n==1)store.saveActive(m.id);
    }
    Engine engine;Window window(engine,store,nullptr);window.resize(1460,850);window.show();
    auto *toggle=window.findChild<QPushButton*>("toggleScale");if(!toggle)return 5;
    if(!toggle->isHidden())toggle->click();
    for(auto *b:window.findChildren<QPushButton*>())if(b->text()=="Речь"&&b->isVisible()){b->click();break;}
    std::unique_ptr<QWidget> dock(window.createEmotionDock());dock->show();
    QTimer::singleShot(550,&window,[&]{
        if(engine.testDb.load()!=-30||engine.preview().image.isNull()){app.exit(6);return;}
        int lookCount=0;
        for(auto *b:dock->findChildren<QPushButton*>())if(b->text().endsWith("Demo"))++lookCount;
        if(lookCount!=1){app.exit(22);return;}
        dock->hide();
        auto *tabs=window.findChild<QTabBar*>("workspace");
        auto *lib=window.findChild<QPushButton*>("libraryToggle");
        if(!tabs||tabs->count()!=5||!lib){app.exit(26);return;}
        lib->click();lib->click();toggle->click();QApplication::processEvents();
        auto image=window.grab().toImage();
        if(image.width()<1200||!image.save("editor-2.2.png")){app.exit(7);return;}
        for(int i=1;i<=3;i++){tabs->setCurrentIndex(i);QApplication::processEvents();}
        auto *gallery=window.findChild<QScrollArea*>("gallery");
        if(!gallery||gallery->widget()->findChildren<QPushButton*>("combination").size()!=9){app.exit(27);return;}
        if(!window.grab().save("combinations-2.2.png")){app.exit(28);return;}
        gallery->widget()->findChildren<QPushButton*>("combination").at(4)->click();
        if(tabs->currentIndex()!=0||engine.preview().layers.front().id!="piece1"){app.exit(29);return;}
        for(auto *b:window.findChildren<QPushButton*>())if(b->text()=="Отменить"){b->click();break;}
        if(engine.preview().layers.front().id!="piece0"){app.exit(30);return;}
        tabs->setCurrentIndex(4);
        auto *slider=window.findChild<QSlider*>("simulation");
        auto *library=window.findChild<QListWidget*>();
        if(!slider||slider->value()!=-30||!library||library->count()!=2){app.exit(8);return;}
        for(int row=0;row<library->count();++row){
            const auto name=library->item(row)->text();
            if(name!="Модель 01"&&name!="Модель 02"){app.exit(9);return;}
        }
        auto *nav=window.findChild<QTabBar*>("navigation",Qt::FindDirectChildrenOnly);
        if(!nav||nav->count()!=6){app.exit(10);return;}
        for(int i=5;i>=0;--i){nav->setCurrentIndex(i);if(engine.testDb.load()!=-30){app.exit(11);return;}}
        auto *manage=window.findChild<QPushButton*>("manageEmotions");
        auto *strip=window.findChild<QTabBar*>("emotionStrip");
        if(!manage||!strip||strip->count()!=2){app.exit(16);return;}
        manage->click();strip->setCurrentIndex(1);
        if(!manage->isChecked()||engine.testDb.load()!=-30){app.exit(17);return;}
        strip->setCurrentIndex(0);manage->click();
        nav->setCurrentIndex(3);
        auto foldButton=[&]()->QPushButton*{
            QApplication::processEvents();
            for(auto *b:window.findChildren<QPushButton*>("foldToggle"))if(b->isVisible())return b;
            return nullptr;
        };
        auto *fold=foldButton();if(!fold||fold->isChecked()){app.exit(14);return;}
        fold->click();nav->setCurrentIndex(2);nav->setCurrentIndex(3);
        fold=foldButton();if(!fold||!fold->isChecked()){app.exit(15);return;}
        nav->setCurrentIndex(0);
        MeterWidget *meter=nullptr;for(auto *w:window.findChildren<QWidget*>())if(auto *m=dynamic_cast<MeterWidget*>(w))meter=m;
        if(!meter){app.exit(12);return;}
        meter->moveMark(2,-20);
        const auto updated=engine.preview();
        if(updated.frame.db!=-20||updated.frame.level!=3){app.exit(13);return;}
        meter->moveMark(3,-30);
        auto verifyTips=[](Window &w){
            QStringList labels;
            for(auto *b:w.findChildren<QPushButton*>())labels<<b->text();
            if(!labels.contains(T("Импорт модели","Import model"))||!labels.contains(T("Экспорт модели","Export model"))
                ||!labels.contains(T("Проверить обновления","Check for updates")))return false;
            auto tips=w.findChildren<QLabel*>("instantHelp");
            if(tips.size()<12)return false;
            for(auto *tip:tips){
                QEnterEvent enter(QPointF(2,2),QPointF(2,2),QPointF(20,20));
                QApplication::sendEvent(tip,&enter);
                auto *popup=tip->findChild<QLabel*>("helpPopup");
                if(!popup||popup->text().trimmed().isEmpty()||popup->height()<popup->fontMetrics().height()+18)return false;
                QEvent leave(QEvent::Leave);QApplication::sendEvent(tip,&leave);
            }
            return true;
        };
        if(!verifyTips(window)){app.exit(18);return;}
        englishUi=true;
        {Engine second;Window english(second,store,nullptr);if(!verifyTips(english)){app.exit(19);return;}}
        englishUi=false;
        bool tried=false;
        for(auto *b:window.findChildren<QPushButton*>())if(b->text()=="Образы"){
            QTimer::singleShot(0,&window,[&]{
                if(auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget())){
                    for(auto *next:dialog->findChildren<QPushButton*>())if(next->text()=="Далее"){next->click();tried=true;}
                    dialog->reject();
                }
            });
            b->click();break;
        }
        if(!tried||engine.preview().layers.size()!=3){app.exit(23);return;}
        tabs->setCurrentIndex(0);QApplication::processEvents();
        auto *browser=window.findChild<QScrollArea*>("partBrowser");
        auto *inspector=window.findChild<QScrollArea*>("inspector");
        auto *save=window.findChild<QPushButton*>("saveDraft");
        if(!browser||!inspector||!save){app.exit(31);return;}
        auto *item=browser->widget()->findChild<QPushButton*>("part_piece6");
        if(!item){app.exit(32);return;}item->click();
        auto *more=inspector->widget()->findChild<QPushButton*>("editSelected");
        if(!more){app.exit(33);return;}more->click();QApplication::processEvents();
        bool opened=false;
        for(auto *b:window.findChildren<QPushButton*>("foldToggle"))
            if(b->isVisible()&&b->isChecked()&&b->property("itemKey").toString().endsWith("/piece6"))opened=true;
        if(!opened||tabs->currentIndex()!=4||nav->currentIndex()!=2){app.exit(34);return;}
        tabs->setCurrentIndex(0);QApplication::processEvents();
        PreviewWidget *canvas=nullptr;
        for(auto *w:window.findChildren<QWidget*>())if(auto *view=dynamic_cast<PreviewWidget*>(w))canvas=view;
        if(!canvas){app.exit(35);return;}
        QKeyEvent right(QEvent::KeyPress,Qt::Key_Right,Qt::NoModifier);
        QApplication::sendEvent(canvas,&right);save->click();
        if(engine.preview().layers.size()!=3||engine.preview().layers.back().x!=1){for(auto &v:engine.preview().layers)qDebug()<<QString::fromStdString(v.id)<<v.x;app.exit(36);return;}
        int current=library->currentRow();library->setCurrentRow(1-current);library->setCurrentRow(current);
        if(engine.preview().layers.back().x!=1){app.exit(37);return;}
        auto saved=store.loadAll();auto active=store.active();
        auto found=std::find_if(saved.begin(),saved.end(),[&](auto &m){return m.id==active;});
        if(found==saved.end()||found->layers.back().x!=1||found->looks.size()!=1||found->submodels.size()!=1){app.exit(38);return;}
        auto file=store.imagePath(*found,found->layers.back().image);
        if(!QFile::rename(file,file+".bak")){app.exit(39);return;}
        bool warned=false;
        QTimer::singleShot(0,&window,[&]{
            if(auto *box=qobject_cast<QMessageBox*>(QApplication::activeModalWidget())){warned=true;box->reject();}
        });
        save->click();
        if(!warned||!QFile::rename(file+".bak",file)||engine.preview().layers.size()!=3){app.exit(40);return;}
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
        app.exit(checked?0:21);
    });
    return app.exec();
}
