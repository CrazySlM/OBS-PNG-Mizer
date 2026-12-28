// SPDX-License-Identifier: GPL-2.0-or-later
#include "window.hpp"
#include "i18n.hpp"
#include "outputs.hpp"
#include "animation_dialog.hpp"
#include "canvas.hpp"
#include <QGridLayout>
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
    w->setProperty("item",true);w->setIcon(icon);w->setIconSize({42,42});
    w->setCheckable(true);w->setChecked(on);w->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
    w->setMinimumHeight(50);w->setToolTip(w->text());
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
void Window::changeMode(int next){
    if(next<0||next>4)return;
    QSettings prefs(store.root()+"/editor.ini",QSettings::IniFormat);
    if(isVisible())prefs.setValue("layout22/"+QString::number(mode),panes->saveState());
    mode=next;const bool settings=mode==4;
    if(settings){panel(browser);panel(inspector);panel(gallery);artwork.clear();}
    if(mode==3)sheet=0;
    preview->solo.clear();preview->compare=false;preview->unsetCursor();dragLayer=-1;
    settingsNav->setVisible(settings);pages->setVisible(settings);
    browser->setVisible(mode<3);inspector->setVisible(!settings);
    gallery->setVisible(mode==3);stage->setVisible(mode!=3);
    inactive->setVisible(settings);emotionBar->setVisible(settings||mode==0);
    emotionPanel->setVisible(!emotionBar->isHidden()&&findChild<QPushButton*>("manageEmotions")->isChecked());
    if(settings)mainLayout->insertWidget(mainLayout->indexOf(meter),voiceBar);
    else stageLayout->insertWidget(stageLayout->indexOf(status),voiceBar);
    if(!settings)previewToggle->setChecked(true);
    meter->setVisible(mode!=3&&meter->property("expanded").toBool());
    hint->setVisible(mode==0);
    section=settings?settingsNav->currentIndex():mode==0?3:0;
    if(settings){
        const int page[]={0,0,2,2,1,3};
        pages->setCurrentIndex(page[section]);refreshLayers();refreshEditor();
    }else pages->setCurrentIndex(0);
    if(!panes->restoreState(prefs.value("layout22/"+QString::number(mode)).toByteArray())){
        panes->setSizes({235,270,890,610,470,330});
    }
    browser->verticalScrollBar()->setValue(0);inspector->verticalScrollBar()->setValue(0);
    refreshStudio();
}
void Window::refreshStudio(){
    if(!workspace||draft.id.empty()||mode==4||!isVisible())return;
    auto *left=panel(browser),*right=panel(inspector);
    auto *grid=panel(gallery);
    dragLayer=-1;preview->unsetCursor();
    if(mode==0)showParts(left,right);
    if(mode==1)showChannels(left);
    if(mode==2)showLooks(left);
    if(mode==3)showGallery(grid,right);
    if(mode==1||mode==2)showActions(right);
    left->addStretch();right->addStretch();grid->addStretch();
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
std::set<std::string> Window::currentLook()const{
    std::set<std::string> selected;
    for(auto &l:draft.layers)if(l.enabled&&l.trigger==LayerTrigger::Manual)selected.insert(l.id);
    for(auto &group:variants(draft)){
        bool taken=false;
        for(auto i:group)if(selected.count(draft.layers[i].id)){
            if(taken)selected.erase(draft.layers[i].id);
            taken=true;
        }
        if(!taken)selected.insert(draft.layers[group.front()].id);
    }
    return selected;
}
void Window::wearDraft(const std::set<std::string> &ids){
    preview->previous=preview->data;
    for(auto &l:draft.layers)if(l.trigger==LayerTrigger::Manual)l.enabled=ids.count(l.id)!=0;
    dragLayer=-1;markDirty();engine.wear(draft.id,ids);
    for(auto &t:outputs.snapshot())if(t.model==draft.id)t.player->wear(draft.id,ids);
    preview->solo.clear();refreshStudio();
}
void Window::editPart(size_t n){
    if(n>=draft.layers.size())return;
    picked=draft.layers[n].id;
    workspace->setCurrentIndex(4);
    if(!draft.layers[n].allows(level().db))inactive->setChecked(true);
    settingsNav->setCurrentIndex(draft.layers[n].part?3:2);
    refreshLayers();
    auto key="expanded/"+str(draft.id)+"/layer/"+str(picked);
    for(auto *b:layerPanel->findChildren<QPushButton*>("foldToggle"))if(b->property("itemKey").toString()==key){
        b->setChecked(true);
        QTimer::singleShot(0,b,[this,b]{if(auto *area=qobject_cast<QScrollArea*>(pages->currentWidget()))area->ensureWidgetVisible(b);});
        break;
    }
}
void Window::showParts(QVBoxLayout *left,QVBoxLayout *right){
    label(left,T("Группы частей","Part groups"),17);
    auto *add=row(left);
    action(add,T("+ Часть","+ Part"),[this]{section=3;addLayer(false);});
    action(add,T("+ Аксессуар","+ Accessory"),[this]{section=2;addLayer(false);});
    const auto look=currentLook();
    auto selected=std::find_if(draft.layers.begin(),draft.layers.end(),[this](auto &l){return l.id==picked;});
    if(selected==draft.layers.end()&&!draft.layers.empty()){
        selected=draft.layers.begin();picked=selected->id;
    }
    std::vector<std::pair<QString,std::vector<size_t>>> groups;
    std::map<std::string,size_t> indices;
    for(size_t i=0;i<draft.layers.size();++i){
        auto &l=draft.layers[i];
        auto key=l.group.empty()?(l.part?"0":"1"):"2"+l.group;
        if(indices.emplace(key,groups.size()).second)
            groups.push_back({l.group.empty()?(l.part?T("Части","Parts"):T("Аксессуары","Accessories")):str(l.group),{}});
        groups[indices.at(key)].second.push_back(i);
    }
    for(auto &entry:groups){
        const auto &items=entry.second;
        bool single=std::any_of(items.begin(),items.end(),[&](auto i){auto &l=draft.layers[i];return !l.group.empty()&&l.exclusive;});
        auto *header=row(left);label(header,entry.first,14);header->addStretch();
        label(header,single?T("Один вариант","Choose one"):T("Несколько","Multiple"));
        auto *fold=new QPushButton;fold->setFixedWidth(32);fold->setCheckable(true);header->addWidget(fold);
        auto *block=new QWidget;left->addWidget(block);auto *contents=new QVBoxLayout(block);
        contents->setContentsMargins(0,0,0,0);contents->setSpacing(5);
        auto file=store.root()+"/editor.ini";
        auto key="groupFold/"+str(draft.id)+"/"+str(draft.layers[items.front()].id);
        auto collapse=[block,fold](bool closed){
            block->setVisible(!closed);fold->setText(closed?"⌄":"⊟");
            fold->setToolTip(closed?T("Развернуть","Expand"):T("Свернуть","Collapse"));
        };
        fold->setChecked(QSettings(file,QSettings::IniFormat).value(key,false).toBool());collapse(fold->isChecked());
        connect(fold,&QPushButton::toggled,block,[collapse,file,key](bool closed){collapse(closed);QSettings(file,QSettings::IniFormat).setValue(key,closed);});
        for(auto i:items){
            auto &v=draft.layers[i];auto *line=row(contents);
            bool manual=v.trigger==LayerTrigger::Manual;
            auto choose=[this,i,single]{
                auto ids=currentLook();auto &v=draft.layers[i];
                if(single){
                    for(auto &s:draft.layers)if(s.group==v.group)ids.erase(s.id);
                    ids.insert(v.id);
                }else if(!ids.erase(v.id))ids.insert(v.id);
                wearDraft(ids);
            };
            auto *b=action(line,str(v.name),[this,i,choose,single,manual]{
                picked=draft.layers[i].id;localPose=false;preview->solo.clear();
                inspector->verticalScrollBar()->setValue(0);
                if(single&&manual)choose();else refreshStudio();
            });
            b->setObjectName("part_"+str(v.id));
            auto img=sprite(v.image);
            if(!img.isNull())img=img.copy(textureBounds(img));
            tile(b,QPixmap::fromImage(img),v.id==picked);
            if(manual){
                auto *toggle=action(line,look.count(v.id)?"✓":"○",choose);
                toggle->setFixedSize(34,34);toggle->setCheckable(true);toggle->setChecked(look.count(v.id));
                toggle->setToolTip(T("Включить или выключить","Toggle visibility"));toggle->setObjectName("wear_"+str(v.id));
            }else label(line,T("Авто","Auto"));
        }
    }
    if(selected==draft.layers.end()){
        hint->clear();label(left,T("Добавьте часть или перетащите PNG на холст.","Add a part or drop a PNG on the canvas."));
        label(right,T("Основная модель","Base model"),17);
        label(right,T("Для цельного персонажа настройте спрайты на уровнях громкости. Для сборной модели добавьте части слева.","Set up voice sprites for a single image avatar or add individual parts on the left."));
        action(right,T("Настроить громкость","Set up volume"),[this]{workspace->setCurrentIndex(4);settingsNav->setCurrentIndex(0);});
        action(right,T("Открыть библиотеку","Open library"),[this]{libraryToggle->setChecked(true);});
        return;
    }
    size_t n=size_t(selected-draft.layers.begin());auto &l=*selected;
    section=l.part?3:2;dragLayer=int(n);
    if(!l.locked)preview->setCursor(Qt::SizeAllCursor);
    hint->setText(l.locked?T("Положение закреплено","Position locked"):T("Перетащите выбранную часть · Стрелки ±1 px · Shift ±10 px","Drag the selected part · Arrows ±1 px · Shift ±10 px"));
    label(right,str(l.name),17);
    auto *group=row(right);
    auto *name=new QLineEdit(str(l.group));name->setPlaceholderText(T("Название группы","Group name"));name->setMaxLength(80);group->addWidget(name);
    auto *single=new QCheckBox(T("Один вариант","Exclusive"));single->setChecked(l.exclusive);group->addWidget(single);
    connect(name,&QLineEdit::textChanged,name,[this,single,n](const QString &text){
        auto key=text.trimmed().toStdString();
        for(auto &other:draft.layers)if(other.id!=draft.layers[n].id&&other.group==key){single->setChecked(other.exclusive);break;}
    });
    auto apply=[this,n,name,single]{
        auto &l=draft.layers[n];auto key=name->text().trimmed().toStdString();
        l.group=key;l.exclusive=!key.empty()&&single->isChecked();
        if(!key.empty())for(auto &v:draft.layers)if(v.group==key)v.exclusive=l.exclusive;
        wearDraft(currentLook());
    };
    connect(name,&QLineEdit::returnPressed,name,apply);
    action(right,T("Применить группу","Apply group"),apply);
    label(right,T("Крепление","Attachment"),14);
    auto *parent=new QComboBox;parent->addItem(T("Без родителя","No parent"),QString());
    for(auto &v:draft.layers){
        std::set<std::string> seen{l.id};auto p=v.id;
        while(!p.empty()&&seen.insert(p).second){
            auto it=std::find_if(draft.layers.begin(),draft.layers.end(),[&](auto &a){return a.id==p;});
            p=it==draft.layers.end()?std::string{}:it->parent;
        }
        if(p.empty())parent->addItem(str(v.name),str(v.id));
    }
    parent->setCurrentIndex(std::max(0,parent->findData(str(l.parent))));parent->setEnabled(!l.locked);right->addWidget(parent);
    connect(parent,&QComboBox::activated,parent,[this,n,parent]{draft.layers[n].parent=parent->currentData().toString().toStdString();markDirty();});
    action(right,T("Привязки к вариантам…","Variant anchors…"),[this,n]{anchorDialog(n);})->setEnabled(!l.locked&&draft.layers.size()>1);
    label(right,T("Положение на холсте","Placement"),14);
    auto *scope=new QComboBox;scope->addItem(T("Общее положение","Default position"));
    scope->addItem(T("На метке ","At marker ")+QString::number(level().db)+" dB");
    localPose=l.poses.count(level().db)!=0;
    scope->setCurrentIndex(localPose);scope->setEnabled(!l.locked);right->addWidget(scope);
    connect(scope,&QComboBox::activated,scope,[this,n](int i){
        localPose=i!=0;auto &l=draft.layers[n];
        if(localPose)l.poses.emplace(level().db,l.pose(level().db));else l.poses.erase(level().db);
        markDirty();refreshStudio();
    });
    auto *fields=new QGridLayout;right->addLayout(fields);
    Pose pose=l.pose(level().db);
    auto field=[&](int i,QString caption,double Pose::*member,double Layer::*base,double min,double max,double factor){
        auto *box=new QDoubleSpinBox;box->setKeyboardTracking(false);box->setDecimals(1);box->setRange(min,max);
        box->setValue(pose.*member*factor);box->setEnabled(!l.locked);
        auto *title=new QLabel(caption);fields->addWidget(title,i/2*2,i%2);fields->addWidget(box,i/2*2+1,i%2);
        connect(box,&QDoubleSpinBox::valueChanged,box,[this,n,member,base,factor](double v){
            auto &l=draft.layers[n];if(localPose){auto p=l.pose(level().db);p.*member=v/factor;l.poses[level().db]=p;}
            else l.*base=v/factor;
            markDirty();
        });
    };
    field(0,"X, px",&Pose::x,&Layer::x,-8192,8192,1);field(1,"Y, px",&Pose::y,&Layer::y,-8192,8192,1);
    field(2,T("Масштаб, %","Scale, %"),&Pose::scale,&Layer::scale,1,400,100);
    field(3,T("Поворот, °","Rotation, °"),&Pose::angle,&Layer::angle,-180,180,1);
    auto *lock=new QCheckBox(T("Закрепить положение","Lock placement"));right->addWidget(lock);lock->setChecked(l.locked);
    connect(lock,&QCheckBox::toggled,lock,[this,n](bool on){draft.layers[n].locked=on;markDirty();refreshStudio();});
    auto *solo=new QCheckBox(T("Показать только эту часть","Show only this part"));right->addWidget(solo);solo->setChecked(preview->solo==l.id);
    connect(solo,&QCheckBox::toggled,solo,[this,n](bool on){preview->solo=on?draft.layers[n].id:std::string{};updatePreview();preview->update();});
    label(right,T("Движение","Motion"),14);
    action(right,T("Редактор кадров","Frame editor"),[this,n]{
        auto &v=draft.layers[n];auto clip=editAnimation(this,store,draft,v.animation,v.image,false,&v,level().db,sub()?sub()->id:std::string{});
        if(clip&&!clip->empty()){v.animation=std::move(*clip);v.image=v.animation.front().image;markDirty();refreshStudio();}
    });
    action(right,T("Все настройки части →","All part settings →"),[this,n]{editPart(n);})->setObjectName("editSelected");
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
void Window::showGallery(QVBoxLayout *grid,QVBoxLayout *right){
    auto sets=variants(draft);
    auto chosen=currentLook();
    // Mixed radix enumeration keeps the number of rendered previews bounded.
    size_t count=1;
    for(auto &group:sets){
        if(count>std::numeric_limits<size_t>::max()/group.size()){
            count=std::numeric_limits<size_t>::max();break;
        }
        count*=group.size();
    }
    constexpr size_t perPage=20;
    sheet=std::min(sheet,(count-1)/perPage);
    auto *bar=row(grid);
    label(bar,T("Сочетания","Combinations")+"  ·  "+QString::number(qulonglong(count)),17);
    bar->addStretch();
    action(bar,"‹",[this]{if(sheet)--sheet;refreshStudio();})->setEnabled(sheet>0);
    label(bar,QString("%1 / %2").arg(qulonglong(sheet+1)).arg(qulonglong(1+(count-1)/perPage)));
    action(bar,"›",[this]{++sheet;refreshStudio();})->setEnabled(sheet<(count-1)/perPage);
    auto *tiles=new QGridLayout;grid->addLayout(tiles);tiles->setSpacing(9);
    auto start=sheet*perPage;
    for(size_t i=0;i<std::min(perPage,count-start);++i){
        auto ids=chosen;auto cursor=start+i;QStringList names;
        for(auto it=sets.rbegin();it!=sets.rend();++it){
            for(auto index:*it)ids.erase(draft.layers[index].id);
            auto &v=draft.layers[it->at(cursor%it->size())];cursor/=it->size();
            ids.insert(v.id);names.prepend(str(v.name));
        }
        auto *button=new QPushButton;button->setObjectName("combination");button->setToolTip(names.join(" · "));
        button->setIcon(portrait(ids,192));button->setIconSize({150,150});button->setMinimumSize(86,120);
        button->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        button->setCheckable(true);button->setChecked(ids==chosen);
        tiles->addWidget(button,int(i/4),int(i%4));
        connect(button,&QPushButton::clicked,button,[this,ids]{
            workspace->setCurrentIndex(0);wearDraft(ids);
        });
    }
    label(right,T("Примерка","Try on"),17);
    label(right,T("Выберите миниатюру, чтобы открыть набор в редакторе. Показаны начальные кадры при выбранной эмоции и громкости.","Choose a thumbnail to open it in the editor. Previews use first frames at the selected expression and volume."));
    if(sets.empty())label(right,T("На вкладке частей добавьте группы и включите Один вариант.","Create exclusive groups on the parts tab."));
    for(auto &s:sets)label(right,str(draft.layers[s.front()].group)+"  ·  "+QString::number(qulonglong(s.size())),14);
    label(right,T("Дополнительные части","Optional parts"),14);
    for(auto &v:draft.layers)if(v.trigger==LayerTrigger::Manual){
        if(std::any_of(sets.begin(),sets.end(),[&](auto &g){return draft.layers[g.front()].group==v.group;}))continue;
        auto *check=new QCheckBox(str(v.name));right->addWidget(check);check->setChecked(chosen.count(v.id));
        connect(check,&QCheckBox::toggled,check,[this,id=v.id](bool on){
            auto ids=currentLook();if(on)ids.insert(id);else ids.erase(id);wearDraft(ids);
        });
    }
}
void Window::showLooks(QVBoxLayout *left){
    label(left,T("Образы","Looks"),17);
    auto *save=action(left,T("+ Сохранить образ","+ Save look"),[this]{
        auto key=QInputDialog::getText(this,T("Новый образ","New look"),T("Название","Name")).trimmed().toStdString();
        if(key.empty())return;
        if(draft.looks.count(key)&&QMessageBox::question(this,"PNG-Mizer",T("Заменить образ?","Replace look?"))!=QMessageBox::Yes)return;
        draft.looks[key]=currentLook();markDirty();refreshStudio();
    });
    save->setProperty("primary",true);
    label(left,T("Выбранная эмоция сохраняется при смене образа.","Switching looks keeps the current expression."));
    auto current=currentLook();
    for(auto &p:draft.looks){
        auto *line=row(left);
        auto *b=action(line,str(p.first),[this,ids=p.second]{wearDraft(ids);});
        tile(b,portrait(p.second,96),current==p.second);
        action(line,"×",[this,key=p.first]{
            if(QMessageBox::question(this,"PNG-Mizer",T("Удалить образ ","Delete look ")+str(key)+"?")==QMessageBox::Yes){
                draft.looks.erase(key);markDirty();refreshStudio();
            }
        })->setToolTip(T("Удалить образ","Delete look"));
    }
    label(left,T("Аксессуары","Accessories"),14);
    for(auto &v:draft.layers)if(!v.part&&v.trigger==LayerTrigger::Manual){
        auto *b=action(left,str(v.name),[this,id=v.id,group=v.group]{
            auto ids=currentLook();
            if(!group.empty()&&std::any_of(draft.layers.begin(),draft.layers.end(),[&](auto &l){return l.group==group&&l.exclusive;})){
                for(auto &l:draft.layers)if(l.group==group)ids.erase(l.id);
                ids.insert(id);
            }else if(!ids.erase(id))ids.insert(id);
            wearDraft(ids);
        });
        tile(b,QPixmap::fromImage(sprite(v.image)),current.count(v.id));
    }
}
void Window::showActions(QVBoxLayout *right){
    label(right,T("Быстрые действия","Quick actions"),17);
    label(right,T("Эмоции","Expressions"),14);
    auto *choices=new QGridLayout;right->addLayout(choices);
    for(int i=-1;i<int(draft.submodels.size());++i){
        auto *b=new QPushButton(i<0?T("Основа","Base"):str(draft.submodels[size_t(i)].name));
        b->setCheckable(true);b->setChecked(editSub==i);b->setMinimumHeight(34);b->setObjectName("expression");
        choices->addWidget(b,(i+1)/2,(i+1)%2);
        connect(b,&QPushButton::clicked,b,[this,i]{selectEditor(i);});
    }
    label(right,T("Реакции · предпросмотр","Reactions · preview"),14);
    auto id=sub()?sub()->id:std::string{};
    auto voice=resolveProfile(draft,id);
    int count=0;
    for(auto &v:voice.levels)for(size_t i=0;i<v.idle.size();++i){
        auto &event=v.idle[i];if(!event.button||event.name.empty())continue;
        auto caption=str(event.name);
        action(right,"▷  "+caption+"   ·   "+QString::number(v.db)+" dB",[this,id,i,db=v.db,name=event.name]{
            engine.triggerIdle(draft.id,id,db,i,name);
        });++count;
    }
    for(auto &v:draft.layers)for(size_t j=0;j<v.events.size();++j){
        auto &e=v.events[j];if(!v.allows(level().db))continue;
        auto title=str(v.name)+" · "+(e.name.empty()?QString::number(qulonglong(j+1)):str(e.name));
        action(right,"▷  "+title,[this,id=v.id,j]{
            if(!engine.playEvent(draft.id,id,j))QMessageBox::information(this,"PNG-Mizer",T("Включите часть или разрешите показ события на скрытом слое.","Enable the part or allow the event to reveal a hidden layer."));
        });++count;
    }
    if(!count)label(right,T("Назовите анимацию на метке громкости или добавьте событие части.","Name an animation on a voice marker or add a part event."));
    action(right,T("Настроить анимации →","Edit animations →"),[this]{workspace->setCurrentIndex(4);settingsNav->setCurrentIndex(1);});
}
void Window::showChannels(QVBoxLayout *left){
    label(left,T("Каналы анимации","Animation channels"),17);
    label(left,T("Голос и мимика","Voice and face"),14);
    action(left,T("Громкость и эмоция →","Volume and expression →"),[this]{workspace->setCurrentIndex(4);settingsNav->setCurrentIndex(0);});
    label(left,T("Уровни громкости · ","Voice markers · ")+QString::number(qulonglong(profile().levels.size())));
    label(left,T("Независимые части","Independent parts"),14);
    const QStringList modes={T("Вручную","Manual"),T("Эмоция","Emotion"),T("Громкость","Volume"),T("Эмоция + громкость","Emotion + volume")};
    for(size_t i=0;i<draft.layers.size();++i){
        auto &l=draft.layers[i];
        auto *b=action(left,str(l.name),[this,i]{editPart(i);});
        tile(b,QPixmap::fromImage(sprite(l.image)),false);
        label(left,modes.value(int(l.trigger))+T(" · кадров %1 · событий %2"," · %1 frames · %2 events")
            .arg(qulonglong(l.animation.size())).arg(qulonglong(l.events.size())));
        for(auto &e:l.events)label(left,QString("%1–%2 s   ·   %3%").arg(e.minSeconds).arg(e.maxSeconds).arg(e.chance));
    }
    if(draft.layers.empty())label(left,T("Добавьте глаза, рот и другие части на первой вкладке.","Add eyes, mouth and other parts on the first tab."));
}
}
