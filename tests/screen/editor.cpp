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
#include <QTabBar>
#include <QImageReader>
#include <QDebug>
#include <QSlider>
namespace mizer {
// Only OBS services are replaced. Widgets, model storage and rendering of the window are production code.
Hotkeys::Hotkeys(Engine &e):engine(e){}
Hotkeys::~Hotkeys()=default;
void Hotkeys::sync(const std::vector<Model>&){}
Engine::Engine()=default;
Engine::~Engine()=default;
void Engine::setModel(Model m,QString dir){current={m,dir,1};}
void Engine::reconnectAudio(){}
void Engine::clearEmotion(){}
void Engine::triggerEmotion(const std::string&,const std::string&){}
void Engine::holdSubmodel(const std::string&,const std::string&,bool){}
std::set<std::string> Engine::outfit(){return {};}
void Engine::wear(const std::string&,const std::set<std::string>&){}
void Engine::toggleLayer(const std::string&,const std::string&){}
void Engine::triggerIdle(const std::string&,const std::string&,int,size_t,const std::string&){}
std::string Engine::activeEmotion(){return {};}
std::set<std::string> Engine::activeLayers(){return {};}
Engine::Preview Engine::preview(const std::string&){
    Preview p;p.frame.db=testDb.load();p.textures=imageFiles(current.model).size();
    for(size_t i=0;i<current.model.levels.size();++i)if(p.frame.db>=current.model.levels[i].db)p.frame.level=i;
    p.image.load(current.dir+"/"+QString::fromStdString(current.model.levels[p.frame.level].image));return p;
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
        Layer arm;arm.id="arm";arm.name="Рука";arm.part=true;arm.enabled=true;arm.image=m.levels[0].image;arm.animation={{arm.image,.12},{arm.image,.12}};arm.animation[1].offset.angle=20;m.layers.push_back(arm);
        Submodel em;em.id="happy";em.name="Радость";syncMarkers(m,em);m.submodels.push_back(em);
        m.looks["Demo"]={"arm"};
        if(!store.save(m))return 4;
        if(n==1)store.saveActive(m.id);
    }
    Engine engine;Window window(engine,store,nullptr);window.resize(1460,850);window.show();
    auto *toggle=window.findChild<QPushButton*>("toggleScale");if(!toggle)return 5;
    toggle->click();
    for(auto *b:window.findChildren<QPushButton*>())if(b->text()=="Речь"&&b->isVisible()){b->click();break;}
    std::unique_ptr<QWidget> dock(window.createEmotionDock());dock->show();
    QTimer::singleShot(550,&window,[&]{
        if(engine.testDb.load()!=-30||engine.preview().image.isNull()){app.exit(6);return;}
        int lookCount=0;
        for(auto *b:dock->findChildren<QPushButton*>())if(b->text().endsWith("Demo"))++lookCount;
        if(lookCount!=1){app.exit(22);return;}
        dock->hide();
        auto image=window.grab().toImage();
        if(image.width()<1200||!image.save("editor-2.1.png")){app.exit(7);return;}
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
        if(!tried){app.exit(23);return;}
        auto fixture=store.loadAll().front();
        auto &arm=fixture.layers.front();arm.x=230;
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
