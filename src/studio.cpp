// SPDX-License-Identifier: GPL-2.0-or-later
#include "window.hpp"
#include "i18n.hpp"
#include "outputs.hpp"
#include "animation_dialog.hpp"
#include "canvas.hpp"
#include <QGridLayout>
#include <QDialog>
#include <QImageReader>
#include <QInputDialog>
#include <QMessageBox>
#include <QPainter>
#include <QSettings>
#include <QScrollBar>
#include <QSignalBlocker>
#include <limits>

namespace mizer {
namespace {
QString str(const std::string &v){return QString::fromStdString(v);}
QLabel *label(QLayout *layout,QString text,int size=0){
    auto *w=new QLabel(text);layout->addWidget(w);w->setWordWrap(true);w->setTextFormat(Qt::PlainText);
    w->setStyleSheet(size?QString("font-size:%1px;font-weight:600;padding:5px 0;color:#f0f4fc").arg(size):
        "font-size:12px;color:#a7b3c9;padding:2px 0");
    return w;
}
QPushButton *action(QLayout *box,QString text,std::function<void()> fn){
    auto *w=new QPushButton(text);box->addWidget(w);
    QObject::connect(w,&QPushButton::clicked,w,std::move(fn));return w;
}
QHBoxLayout *row(QVBoxLayout *parent){
    auto *h=new QHBoxLayout;parent->addLayout(h);h->setSpacing(5);return h;
}
void tile(QPushButton *w,QPixmap icon,bool on){
    w->setProperty("item",true);w->setIcon(icon);w->setIconSize({28,28});
    w->setCheckable(true);w->setChecked(on);w->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    w->setMinimumHeight(36);w->setToolTip(w->text());
}
QVBoxLayout *panel(QScrollArea *area){
    auto scroll=area->verticalScrollBar()->value();
    if(auto *old=area->takeWidget()){
        old->hide();old->setParent(area);old->deleteLater();
    }
    auto *body=new QWidget;auto *layout=new QVBoxLayout(body);
    layout->setContentsMargins(12,9,12,12);layout->setSpacing(6);area->setWidget(body);
    QTimer::singleShot(0,body,[area,body,scroll]{if(area->widget()==body)area->verticalScrollBar()->setValue(scroll);});
    return layout;
}
using Groups=std::vector<std::vector<size_t>>;
Groups variants(const Model &m){
    std::set<std::string> names;
    for(auto &l:m.layers)if(l.exclusive&&!l.group.empty())names.insert(l.group);
    Groups groups;std::map<std::string,size_t> indices;
    for(size_t i=0;i<m.layers.size();++i){
        auto &l=m.layers[i];
        if(l.trigger!=LayerTrigger::Manual||!names.count(l.group))continue;
        if(indices.emplace(l.group,groups.size()).second)groups.emplace_back();
        groups[indices.at(l.group)].push_back(i);
    }
    return groups;
}
}
void Window::selectSettings(int next){
    if(next<0||next>4)return;
    if(next!=section&&objectList){QSignalBlocker block(objectList);objectList->clearSelection();}
    section=next;dragLayer=-1;revealLayer.clear();preview->solo.clear();preview->unsetCursor();
    const int page[]={0,0,2,2,1};
    pages->setCurrentIndex(page[section]);
    if(auto *all=findChild<QPushButton*>("clearSolo"))all->setVisible(section==2||section==3);
    markerSettings->setVisible(section==0);
    voiceBar->setVisible(section==0||section==2||section==3);
    for(auto *b:voiceBar->findChildren<QPushButton*>()){
        if(b->objectName()=="toggleScale"||b->objectName()=="addMarker")b->setVisible(section==0);
    }
    inactive->setVisible(section==0||section==2||section==3);
    meter->setVisible(section==0&&meter->property("expanded").toBool());
    if(section==2||section==3){refreshMarks();refreshLayers();}else{allLayerMarks=false;refreshMarks();}
    if(section==0||section==1)refreshEditor();
    updateActivity();
}
void Window::changeMode(int next){
    if(next<0||next>2)return;
    QSettings prefs(store.root()+"/editor.ini",QSettings::IniFormat);
    if(isVisible())prefs.setValue("layout23/"+QString::number(mode),panes->saveState());
    mode=next;
    const bool settings=mode==1,plugin=mode==2;
    testLayerButtons.clear();
    if(mode!=0){panel(inspector);panel(gallery);artwork.clear();}
    revealLayer.clear();preview->solo.clear();preview->compare=false;preview->unsetCursor();dragLayer=-1;
    settingsNav->setVisible(settings);pluginNav->setVisible(plugin);
    pages->setVisible(mode!=0);
    inspector->setVisible(mode==0);gallery->hide();stage->setVisible(!plugin);
    emotionBar->setVisible(!plugin);manageEmotions->setVisible(settings);addEmotionButton->setVisible(settings);
    emotionPanel->setVisible(settings&&manageEmotions->isChecked());
    simulationBar->setVisible(mode==0);previewToggle->setVisible(settings);
    if(auto *all=findChild<QPushButton*>("clearSolo"))all->hide();
    inactive->hide();voiceBar->hide();meter->hide();hint->hide();
    undoButton->setVisible(settings);redoButton->setVisible(settings);saveButton->setVisible(settings||dirty);
    libraryToggle->setVisible(!plugin);libraryPane->setVisible(!plugin&&libraryToggle->isChecked());
    modelTitle->setVisible(!plugin);
    if(settings){
        // Exiting preview discards transient layer overrides and synchronizes the selected marker.
        engine.resetPreviewTests();selectSettings(settingsNav->currentIndex());selectEditor(editSub);
    }
    else if(plugin)pages->setCurrentIndex(pluginNav->currentIndex()?3:4);
    else {pages->setCurrentIndex(0);previewToggle->setChecked(true);}
    if(!panes->restoreState(prefs.value("layout23/"+QString::number(mode)).toByteArray()))
        panes->setSizes({220,680,840,560,350});
    refreshStudio();updateActivity();
}
void Window::refreshStudio(){
    if(!workspace||draft.id.empty()||mode!=0||!isVisible())return;
    testLayerButtons.clear();auto *right=panel(inspector);
    showActions(right);right->addStretch();
}
QImage Window::sprite(const std::string &file){
    if(file.empty())return {};
    auto path=store.imagePath(draft,file);
    if(auto *cached=artwork.object(path))return *cached;
    QImageReader reader(path,"png");
    auto size=QSize(draft.width,draft.height).scaled(256,256,Qt::KeepAspectRatio);
    auto image=fitCanvas(reader.read(),size.width(),size.height());
    if(!image.isNull())artwork.insert(path,new QImage(image));
    return image;
}
void Window::tryLook(const std::set<std::string> &ids){
    preview->previous=preview->data;
    engine.wear(draft.id,ids);preview->solo.clear();syncTestButtons();
}
QPixmap Window::portrait(const std::set<std::string> &ids,int size){
    QPixmap icon(size,size);icon.fill(QColor("#171b23"));
    QPainter painter(&icon);painter.setRenderHint(QPainter::SmoothPixmapTransform);
    const auto emotion=sub()?sub()->id:std::string{};
    auto voice=resolveProfile(draft,emotion);
    auto &base=voice.levels[std::min(size_t(mark),voice.levels.size()-1)];
    double k=double(size)/std::max(draft.width,draft.height);
    painter.translate((size-draft.width*k)*.5,(size-draft.height*k)*.5);painter.scale(k,k);
    painter.setClipRect(QRectF(0,0,draft.width,draft.height));
    LayerPlayer player;player.bind({},draft);player.updateContext(draft,emotion,base.db);player.wear(draft,ids);
    auto draw=[&](bool back){
        for(auto &v:player.visible()){
            if(draft.layers[v.index].behind!=back)continue;
            Pose p=player.world(draft,v);
            painter.save();painter.translate(draft.width/2.+p.x,draft.height+p.y);
            painter.rotate(p.angle);painter.scale(p.scale,p.scale);
            painter.drawImage(QRectF(-draft.width/2.,-draft.height,draft.width,draft.height),sprite(v.image));painter.restore();
        }
    };
    draw(true);
    painter.drawImage(QRectF(0,0,draft.width,draft.height),sprite(base.image.empty()?voice.levels.front().image:base.image));
    draw(false);return icon;
}
std::optional<std::set<std::string>> Window::chooseCombination(QWidget *parent,const std::set<std::string> &chosen){
    const auto sets=variants(draft);
    if(sets.empty())return std::nullopt;
    size_t count=1;
    for(const auto &group:sets){
        if(count>std::numeric_limits<size_t>::max()/group.size()){
            count=std::numeric_limits<size_t>::max();break;
        }
        count*=group.size();
    }
    constexpr size_t perPage=20;
    size_t sheet=0;
    std::optional<std::set<std::string>> result;
    QDialog dialog(parent);dialog.setWindowTitle(T("Сочетания образов","Look combinations"));dialog.resize(780,600);
    auto *grid=new QVBoxLayout(&dialog);
    auto *bar=row(grid);
    label(bar,T("Сочетания","Combinations")+"  ·  "+QString::number(qulonglong(count)),17);bar->addStretch();
    auto *previous=new QPushButton("‹");bar->addWidget(previous);
    previous->setToolTip(T("Предыдущая страница сочетаний.","Previous combinations page."));
    auto *page=label(bar,QString());
    auto *next=new QPushButton("›");bar->addWidget(next);
    next->setToolTip(T("Следующая страница сочетаний.","Next combinations page."));
    auto *scroll=new QScrollArea;scroll->setWidgetResizable(true);grid->addWidget(scroll);
    auto *body=new QWidget;scroll->setWidget(body);auto *tiles=new QGridLayout(body);tiles->setSpacing(9);
    auto populate=[&]{
        while(auto *item=tiles->takeAt(0)){delete item->widget();delete item;}
        page->setText(QString("%1 / %2").arg(qulonglong(sheet+1)).arg(qulonglong(1+(count-1)/perPage)));
        previous->setEnabled(sheet>0);next->setEnabled(sheet<(count-1)/perPage);
        const auto start=sheet*perPage;
        for(size_t i=0;i<std::min(perPage,count-start);++i){
            auto ids=chosen;auto cursor=start+i;QStringList names;
            for(auto it=sets.rbegin();it!=sets.rend();++it){
                for(auto index:*it)ids.erase(draft.layers[index].id);
                const auto &v=draft.layers[it->at(cursor%it->size())];cursor/=it->size();
                ids.insert(v.id);names.prepend(str(v.name));
            }
            auto *button=new QPushButton;button->setObjectName("combination");
            button->setToolTip(names.join(" · ")+"\n"+T("Выбрать сочетание для текущего образа.","Choose this combination for the current look."));
            button->setIcon(portrait(ids,192));button->setIconSize({150,150});
            button->setMinimumSize(86,120);button->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
            button->setCheckable(true);button->setChecked(ids==chosen);
            tiles->addWidget(button,int(i/4),int(i%4));
            connect(button,&QPushButton::clicked,&dialog,[&,ids]{result=ids;dialog.accept();});
        }
        scroll->verticalScrollBar()->setValue(0);
    };
    connect(previous,&QPushButton::clicked,&dialog,[&]{if(sheet){--sheet;populate();}});
    connect(next,&QPushButton::clicked,&dialog,[&]{if(sheet<(count-1)/perPage){++sheet;populate();}});
    action(grid,T("Отмена","Cancel"),[&]{dialog.reject();});
    populate();
    if(dialog.exec()!=QDialog::Accepted)return std::nullopt;
    return result;
}
void Window::syncTestButtons(){
    if(testLayerButtons.empty())return;
    const auto active=engine.activeLayers();
    for(const auto &[id,b]:testLayerButtons){
        const bool on=active.count(id)!=0;
        if(b->isChecked()!=on){QSignalBlocker block(b);b->setChecked(on);}
    }
}
void Window::showActions(QVBoxLayout *right){
    label(right,T("Быстрые действия","Quick actions"),17);
    label(right,T("Только предпросмотр. Управление эфиром — в док-панели.",
                  "Preview only. Use the dock for live controls."));
    auto *reset=action(right,T("Сбросить тест","Reset test"),[this]{
        engine.resetPreviewTests();selectEditor(-1);
        if(auto *slider=findChild<QSlider*>("simulation"))slider->setValue(-60);
        engine.testDb=-60;mark=0;refreshMarks();refreshStudio();
    });reset->setObjectName("testReset");
    reset->setToolTip(T("Сбросить временные проверки эмоций, громкости, слоёв и образов. Сохранённая модель не меняется.","Reset temporary expression, volume, layer and look tests. The saved model is unchanged."));
    auto block=[&](const QString &title,const QString &id,int count){
        auto *fold=new QPushButton(title+" ("+QString::number(count)+")");
        fold->setCheckable(true);fold->setToolTip(T("Развернуть или свернуть список проверок.","Expand or collapse the test list."));right->addWidget(fold);
        auto *body=new QWidget;right->addWidget(body);auto *layout=new QVBoxLayout(body);
        layout->setContentsMargins(4,2,4,4);layout->setSpacing(4);
        const auto path=store.root()+"/editor.ini";
        const auto key="quickFold/"+id;
        fold->setObjectName("testFold_"+id);
        fold->setChecked(QSettings(path,QSettings::IniFormat).value(key,false).toBool());
        body->setVisible(fold->isChecked());
        connect(fold,&QPushButton::toggled,body,[body,fold,path,key,title,count](bool open){
            body->setVisible(open);QSettings(path,QSettings::IniFormat).setValue(key,open);
            fold->setText((open?"▾  ":"▸  ")+title+" ("+QString::number(count)+")");
        });
        fold->setText((fold->isChecked()?"▾  ":"▸  ")+title+" ("+QString::number(count)+")");
        return layout;
    };
    const auto itemCount=std::count_if(draft.layers.begin(),draft.layers.end(),[](const Layer &l){return l.quickAccess;});
    if(itemCount){
        auto active=engine.activeLayers();
        auto *layers=block(T("Аксессуары","Accessories"),"layers",int(itemCount));
        for(const auto &l:draft.layers){
            if(!l.quickAccess)continue;
            auto *b=action(layers,str(l.name),[this,id=l.id]{
                preview->previous=preview->data;engine.toggleLayer(draft.id,id);syncTestButtons();
            });
            b->setObjectName("testLayer_"+str(l.id));
            auto img=sprite(l.image);if(!img.isNull())img=img.copy(textureBounds(img));
            tile(b,QPixmap::fromImage(img),active.count(l.id)!=0);
            b->setToolTip(str(l.name)+" · "+T("Переключить видимость только в предпросмотре","Toggle visibility in preview only"));
            testLayerButtons.emplace(l.id,b);
        }
    }
    auto id=sub()?sub()->id:std::string{};
    auto voice=resolveProfile(draft,id);
    int count=0;
    for(const auto &v:voice.levels)for(const auto &event:v.idle)if(!event.image.empty()||!event.animation.empty())++count;
    for(const auto &v:draft.layers)count+=int(v.events.size());
    if(count){
        auto *actions=block(T("Анимации","Animations"),"animations",count);
        for(const auto &v:voice.levels)for(size_t i=0;i<v.idle.size();++i){
            const auto &event=v.idle[i];if(event.image.empty()&&event.animation.empty())continue;
            const auto caption=event.name.empty()?T("IDLE ","Idle ")+QString::number(i+1):str(event.name);
            auto *test=action(actions,"▷  "+caption+"   ·   "+QString::number(v.db)+" dB",[this,id,i,db=v.db,name=event.name]{
                engine.triggerIdle(draft.id,id,db,i,name,true);
            });test->setObjectName(QString("testIdle_%1_%2").arg(v.db).arg(qulonglong(i)));test->setToolTip(T("Проиграть эту анимацию один раз только в предпросмотре.","Play this animation once in preview only."));
        }
        for(const auto &v:draft.layers)for(size_t j=0;j<v.events.size();++j){
            const auto &e=v.events[j];
            auto title=str(v.name)+" · "+(e.name.empty()?QString::number(j+1):str(e.name));
            auto *test=action(actions,"▷  "+title,[this,id=v.id,j]{
                if(!engine.playEvent(draft.id,id,j))QMessageBox::information(this,"PNG-Mizer",
                    T("Проверьте громкость и видимость слоя. Для скрытого слоя можно разрешить показ события.",
                      "Check volume and layer visibility. Reveal on hidden layers can be enabled for the event."));
            });test->setObjectName("testEvent_"+str(v.id)+"_"+QString::number(qulonglong(j)));test->setToolTip(T("Проверить событие слоя в текущем состоянии и громкости, без изменения эфира.","Test the layer event at the current state and volume without changing live output."));
        }
    }
    if(!draft.looks.empty()){
        auto *looks=block(T("Образы","Looks"),"looks",int(draft.looks.size()));
        for(const auto &[name,ids]:draft.looks){
            auto *b=action(looks,str(name),[this,ids]{tryLook(ids);});
            b->setObjectName("testLook");b->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
            b->setToolTip(str(name)+" · "+T("Примерить сохранённый образ только в предпросмотре.","Try the saved look in preview only."));
        }
    }
    if(!itemCount&&!count&&draft.looks.empty())
        label(right,T("Создайте образы или включите быстрые действия для отдельных объектов в настройках модели.",
                      "Create looks or enable quick actions for individual objects in model settings."));
}
}
