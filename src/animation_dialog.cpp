// SPDX-License-Identifier: GPL-2.0-or-later
#include "animation_dialog.hpp"
#include "i18n.hpp"
#include <QDialog>
#include <QCheckBox>
#include <QCache>
#include "canvas.hpp"
#include <QTimer>
#include <QMouseEvent>
#include <QComboBox>
#include <functional>
#include <QDialogButtonBox>
#include <QListWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QFile>
#include <QLabel>
#include <QPushButton>
#include <QDoubleSpinBox>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QIcon>
#include <QPixmap>
namespace mizer {
class FrameCanvas final:public QLabel {
public:
    QPointF previous;
    std::function<void(QPointF)> moveObject;
    void mousePressEvent(QMouseEvent *e)override{previous=e->position();}
    void mouseMoveEvent(QMouseEvent *e)override{
        if(moveObject&&(e->buttons()&Qt::LeftButton))moveObject(e->position()-previous);
        previous=e->position();
    }
};
std::optional<Animation> editAnimation(QWidget *parent,const Store &store,const Model &model,const Animation &initial,const std::string &base,bool objects,const Layer *layer,int db,const std::string &emotion){
    struct Entry{std::string file;QString external;double seconds;std::vector<Overlay> items{};Pose offset{};};
    std::vector<Entry> entries;
    for(const auto &f:initial)entries.push_back({f.image,{},f.seconds,f.objects,f.offset});
    if(entries.empty()&&!base.empty())entries.push_back({base,{},.12});
    QDialog dialog(parent);dialog.setWindowTitle(T("Редактор кадров PNG","PNG frame editor"));dialog.resize(830,objects?780:610);
    auto *root=new QVBoxLayout(&dialog);
    auto *hint=new QLabel(T("Порядок слева направо. Выберите кадр и задайте его длительность. GIF после импорта также можно редактировать здесь.","Left-to-right playback. Select a frame and set its duration. Imported GIF frames can also be edited here."));
    hint->setWordWrap(true);root->addWidget(hint);
    auto *list=new QListWidget;list->setFlow(QListView::LeftToRight);list->setMaximumHeight(115);list->setIconSize(QSize(44,44));root->addWidget(list,1);
    auto *timing=new QHBoxLayout;root->addLayout(timing);timing->addWidget(new QLabel(T("Длительность кадра","Frame duration")));
    auto *duration=new QDoubleSpinBox;duration->setRange(minFrameSeconds,maxFrameSeconds);duration->setDecimals(3);duration->setSingleStep(.02);duration->setSuffix(" s");duration->setKeyboardTracking(false);timing->addWidget(duration);
    duration->setToolTip(T("Время показа выбранного кадра в секундах.","Display duration of the selected frame in seconds."));
    auto *total=new QLabel;timing->addWidget(total,1);
    auto *canvas=new FrameCanvas;canvas->setFixedSize(340,280);canvas->setStyleSheet("background:#17191e");canvas->setAlignment(Qt::AlignCenter);
    root->addWidget(canvas,0,Qt::AlignCenter);
    canvas->setObjectName("frameCanvas");canvas->setToolTip(T("Перетаскивайте мышью выбранный объект или слой в текущем кадре.","Drag the selected object or layer in the current frame."));
    auto *showModel=new QCheckBox(T("Показывать модель","Show model"));
    showModel->setToolTip(T("Показать остальные части модели как подложку для выравнивания.","Show the other model parts as an alignment reference."));showModel->setObjectName("showModel");showModel->setChecked(layer!=nullptr);
    showModel->setVisible(layer!=nullptr);root->addWidget(showModel,0,Qt::AlignCenter);
    auto *controls=new QWidget;auto *objectRow=new QHBoxLayout(controls);root->addWidget(controls);controls->setVisible(objects);
    auto *pick=new QComboBox;objectRow->addWidget(pick);
    auto field=[&](QString prefix,double lo,double hi){
        auto *w=new QDoubleSpinBox;w->setPrefix(prefix);w->setRange(lo,hi);w->setDecimals(1);objectRow->addWidget(w);return w;
    };
    auto *x=field("X ",-8192,8192),*y=field("Y ",-8192,8192),*scale=field("× % ",1,1000),*angle=field("° ",-360,360),*opacity=field("α % ",0,100);
    auto *transform=new QWidget;auto *poseRow=new QHBoxLayout(transform);
    root->addWidget(transform);transform->setVisible(layer!=nullptr);transform->setEnabled(!layer||!layer->locked);
    auto poseField=[&](QString prefix,double lo,double hi){
        auto *w=new QDoubleSpinBox;w->setPrefix(prefix);w->setRange(lo,hi);poseRow->addWidget(w);return w;
    };
    auto *dx=poseField("X ",-8192,8192),*dy=poseField("Y ",-8192,8192);
    auto *zoom=poseField("% ",1,1000),*rotation=poseField("° ",-360,360);
    pick->setToolTip(T("Объект выбранного кадра.","Object of the selected frame."));
    x->setToolTip(T("Смещение объекта по горизонтали в пикселях.","Object horizontal offset in pixels."));
    y->setToolTip(T("Смещение объекта по вертикали в пикселях.","Object vertical offset in pixels."));
    scale->setToolTip(T("Масштаб объекта: 100% — исходный размер.","Object scale: 100% is original size."));
    angle->setToolTip(T("Поворот объекта в градусах.","Object rotation in degrees."));
    opacity->setToolTip(T("Непрозрачность объекта: 0% — невидим, 100% — полностью видим.","Object opacity: 0% is invisible, 100% is fully visible."));
    dx->setToolTip(T("Горизонтальное смещение слоя только в этом кадре, в пикселях.","Horizontal layer offset in this frame only, in pixels."));
    dy->setToolTip(T("Вертикальное смещение слоя только в этом кадре, в пикселях.","Vertical layer offset in this frame only, in pixels."));
    zoom->setToolTip(T("Масштаб слоя только в этом кадре.","Layer scale in this frame only."));
    rotation->setToolTip(T("Поворот слоя только в этом кадре, в градусах.","Layer rotation in this frame only, in degrees."));
    auto current=[&]()->Entry*{int n=list->currentRow();return n>=0&&n<int(entries.size())?&entries[n]:nullptr;};
    auto object=[&]()->Overlay*{auto *e=current();int n=pick->currentIndex();return e&&n>=0&&n<int(e->items.size())?&e->items[n]:nullptr;};
    const double ratio=std::min(340./model.width,280./model.height);
    const int w=std::max(1,int(model.width*ratio)),h=std::max(1,int(model.height*ratio));
    // The reference pose stays still while the selected part and its descendants move.
    Model rig;LayerPlayer player;size_t selected=0;std::string background;
    Pose parentPose;Animation baseClip;Playback baseCursor;
    if(layer){
        rig.layers=model.layers;rig.submodels=model.submodels;
        auto it=std::find_if(rig.layers.begin(),rig.layers.end(),[&](const Layer &l){return l.id==layer->id;});
        selected=size_t(it-rig.layers.begin());
        if(it==rig.layers.end())rig.layers.push_back(*layer);
        auto &target=rig.layers[selected];
        if(!target.group.empty()&&target.exclusive){
            for(auto &sibling:rig.layers)if(sibling.group==target.group&&sibling.id!=target.id)sibling.group.clear(),sibling.enabled=false,sibling.trigger=LayerTrigger::Manual;
        }
        target.group.clear();target.restricted=false;target.enabled=true;target.trigger=LayerTrigger::Manual;
        target.animation={{target.image,.12}};
        target.events.clear();
        player.bind({},rig);player.updateContext(rig,emotion,db);
        for(const auto &v:player.visible())if(rig.layers[v.index].id==target.parent)
            parentPose=player.world(rig,v);
        auto profile=resolveProfile(model,emotion);
        for(const auto &l:profile.levels)if((l.db==db||l.db==-60)&&!l.image.empty()){background=l.image;baseClip=l.animation;}
    }
    QCache<QString,QImage> cache(48);
    auto load=[&](const QString &path){
        if(auto *image=cache.object(path))return *image;
        auto image=fitCanvas(QImage(path),w,h);
        cache.insert(path,new QImage(image));return image;
    };
    auto redraw=[&]{
        auto *e=current();if(!e){canvas->clear();return;}
        QImage result=load(e->external.isEmpty()?store.imagePath(model,e->file):e->external);
        if(layer){
            auto source=result;result=QImage(w,h,QImage::Format_ARGB32_Premultiplied);result.fill(Qt::transparent);
            rig.layers[selected].animation.front().offset=e->offset;
            QPainter p(&result);p.setRenderHint(QPainter::SmoothPixmapTransform);
            auto draw=[&](bool behind){
                for(const auto &v:player.visible()){
                    if(rig.layers[v.index].behind!=behind)continue;
                    if(v.index!=selected&&(!showModel->isChecked()||v.image.empty()))continue;
                    const auto pose=player.world(rig,v);
                    p.save();p.translate(w/2.+pose.x*ratio,h+pose.y*ratio);p.rotate(pose.angle);p.scale(pose.scale,pose.scale);
                    p.drawImage(QPointF(-w/2.,-h),v.index==selected?source:load(store.imagePath(model,v.image)));
                    p.restore();
                }
            };
            draw(true);
            if(showModel->isChecked()&&!background.empty())p.drawImage(0,0,load(store.imagePath(model,background)));
            draw(false);
        }
        if(result.isNull()){result=QImage(w,h,QImage::Format_ARGB32_Premultiplied);result.fill(Qt::transparent);}
        QPainter painter(&result);painter.setRenderHint(QPainter::SmoothPixmapTransform);
        for(const auto &o:e->items){
            painter.save();painter.translate(w/2.+o.x*ratio,h+o.y*ratio);painter.rotate(o.angle);
            painter.scale(o.scale,o.scale);painter.setOpacity(o.opacity/100.);
            painter.drawImage(QPointF(-w/2.,-h),fitCanvas(QImage(store.imagePath(model,o.image)),w,h));painter.restore();
        }
        painter.end();canvas->setPixmap(QPixmap::fromImage(result));
    };
    QTimer live;
    auto *animate=new QCheckBox(T("Анимировать подложку","Animate reference"));
    animate->setToolTip(T("Проигрывать анимацию модели на подложке; не меняет кадры.","Animate the reference model without changing frames."));animate->setVisible(layer!=nullptr);root->addWidget(animate,0,Qt::AlignCenter);
    QObject::connect(showModel,&QCheckBox::toggled,animate,&QWidget::setEnabled);
    QObject::connect(animate,&QCheckBox::toggled,&dialog,[&](bool on){
        if(on)live.start(40);
        else {live.stop();baseCursor.reset();if(!baseClip.empty())background=baseClip.front().image;player.bind({},rig);player.updateContext(rig,emotion,db);redraw();}
    });
    QObject::connect(&live,&QTimer::timeout,&dialog,[&]{
        if(!showModel->isChecked())return;
        player.step(rig,.04);
        if(!baseClip.empty())background=baseCursor.advance(baseClip,background,.04,true);
        parentPose={};
        for(auto &v:player.visible())if(rig.layers[v.index].id==layer->parent)parentPose=player.world(rig,v);
        redraw();
    });
    QObject::connect(showModel,&QCheckBox::toggled,&dialog,redraw);
    for(auto *w:{dx,dy,zoom,rotation})QObject::connect(w,&QDoubleSpinBox::valueChanged,&dialog,[&]{
        if(auto *e=current()){e->offset={dx->value(),dy->value(),zoom->value()/100,rotation->value()};redraw();}
    });
    auto showObject=[&]{
        if(auto *e=current()){
            QSignalBlocker p(dx),q(dy),r(zoom),s(rotation);
            dx->setValue(e->offset.x);dy->setValue(e->offset.y);zoom->setValue(e->offset.scale*100);rotation->setValue(e->offset.angle);
        }
        auto *o=object();for(auto *w:{x,y,scale,angle,opacity})w->setEnabled(o!=nullptr);
        if(o){
            QSignalBlocker a(x),b(y),c(scale),d(angle),f(opacity);
            x->setValue(o->x);y->setValue(o->y);scale->setValue(o->scale*100);angle->setValue(o->angle);opacity->setValue(o->opacity);
        }
        redraw();
    };
    auto showItems=[&](int n){
        QSignalBlocker block(pick);pick->clear();auto *e=current();
        if(e)for(size_t i=0;i<e->items.size();++i)pick->addItem(T("Объект ","Object ")+QString::number(i+1));
        pick->setCurrentIndex(std::clamp(n,0,std::max(0,pick->count()-1)));showObject();
    };
    QObject::connect(pick,&QComboBox::currentIndexChanged,&dialog,showObject);
    for(auto *w:{x,y,scale,angle,opacity})QObject::connect(w,&QDoubleSpinBox::valueChanged,&dialog,[&]{
        auto *o=object();if(!o)return;o->x=x->value();o->y=y->value();o->scale=scale->value()/100.;o->angle=angle->value();o->opacity=int(opacity->value());redraw();
    });
    canvas->moveObject=[&](QPointF delta){if(layer){
        if(layer->locked)return;
        const auto pose=compose(parentPose,layer->pose(db));
        QTransform axes;axes.rotate(pose.angle);axes.scale(ratio*pose.scale,ratio*pose.scale);
        const auto local=axes.inverted().map(delta);
        dx->setValue(dx->value()+local.x());dy->setValue(dy->value()+local.y());
    }else if(object()){x->setValue(x->value()+delta.x()/ratio);y->setValue(y->value()+delta.y()/ratio);}};
    if(objects){
        auto *tools=new QHBoxLayout;root->addLayout(tools);
        auto tool=[&](QString text,auto action){auto *b=new QPushButton(text);tools->addWidget(b);QObject::connect(b,&QPushButton::clicked,&dialog,action);};
        auto importObject=[&](){auto path=QFileDialog::getOpenFileName(&dialog,"PNG",{},"PNG (*.png)");return path.isEmpty()?std::string{}:store.importPng(model,path);};
        tool(T("+ Объект","+ Object"),[&,importObject]{auto *e=current();if(!e||e->items.size()>=16)return;auto f=importObject();if(f.empty())return;e->items.push_back({f});showItems(int(e->items.size())-1);});
        tool(T("Заменить PNG","Replace PNG"),[&,importObject]{if(auto *o=object()){auto f=importObject();if(!f.empty())o->image=f;redraw();}});
        tool(T("Из предыдущего кадра","From previous frame"),[&]{int n=list->currentRow();if(n>0){entries[n].items=entries[n-1].items;showItems(0);}});
        for(int d:{-1,1})tool(d<0?"↓":"↑",[&,d]{int n=pick->currentIndex();auto *e=current();if(!object()||n+d<0||n+d>=int(e->items.size()))return;std::swap(e->items[n],e->items[n+d]);showItems(n+d);});
        tool(T("Убрать объект","Remove object"),[&]{if(object()){auto &v=current()->items;v.erase(v.begin()+pick->currentIndex());showItems(0);}});
    }
    auto updateTotal=[&]{double sum=0;for(const auto &e:entries)sum+=e.seconds;total->setText(T("Всего: ","Total: ")+QString::number(sum,'f',2)+" s");};
    auto title=[&](size_t i){return QString("%1  ·  %2 s").arg(i+1).arg(entries[i].seconds,0,'f',3);};
    auto refresh=[&](int selected){
        QSignalBlocker block(list);list->clear();
        for(size_t i=0;i<entries.size();++i){
            const auto &e=entries[i];const auto path=e.external.isEmpty()?store.imagePath(model,e.file):e.external;
            QPixmap pix(path);auto *item=new QListWidgetItem(QIcon(pix.scaled(44,44,Qt::KeepAspectRatio,Qt::SmoothTransformation)),title(i),list);
            item->setToolTip(QFileInfo(path).fileName());
        }
        if(!entries.empty())list->setCurrentRow(std::clamp(selected,0,int(entries.size())-1));
        QSignalBlocker guard(duration);duration->setEnabled(!entries.empty());if(!entries.empty())duration->setValue(entries[size_t(list->currentRow())].seconds);
        updateTotal();showItems(0);
    };
    QObject::connect(list,&QListWidget::currentRowChanged,&dialog,[&](int row){QSignalBlocker guard(duration);duration->setEnabled(row>=0);if(row>=0)duration->setValue(entries[size_t(row)].seconds);showItems(0);});
    QObject::connect(duration,qOverload<double>(&QDoubleSpinBox::valueChanged),&dialog,[&](double value){int row=list->currentRow();if(row<0)return;entries[size_t(row)].seconds=value;list->item(row)->setText(title(size_t(row)));updateTotal();});
    auto *actions=new QHBoxLayout;root->addLayout(actions);
    auto addButton=[&](QString label,auto fn){auto *b=new QPushButton(label);actions->addWidget(b);QObject::connect(b,&QPushButton::clicked,&dialog,fn);return b;};
    addButton(T("+ PNG","+ PNG"),[&]{
        const auto paths=QFileDialog::getOpenFileNames(&dialog,T("Добавить кадры PNG","Add PNG frames"),{},"PNG (*.png)");
        const size_t count=entries.size()+size_t(paths.size());
        std::set<QString> unique;
        for(const auto &e:entries)unique.insert(e.external.isEmpty()?store.imagePath(model,e.file):e.external);
        for(const auto &path:paths)unique.insert(path);
        if(count>maxAnimationFrames||uint64_t(model.width)*model.height*4*unique.size()>maxAnimationBytes){QMessageBox::warning(&dialog,"PNG",T("Максимум 180 кадров и 256 MiB текстур на анимацию.","Maximum 180 frames and 256 MiB textures per animation."));return;}
        for(const auto &path:paths)entries.push_back({{},path,.12});
        refresh(int(entries.size())-1);
    });
    auto move=[&](int delta){int row=list->currentRow(),next=row+delta;if(row<0||next<0||next>=int(entries.size()))return;std::swap(entries[size_t(row)],entries[size_t(next)]);refresh(next);};
    addButton(T("Влево","Left"),[&]{move(-1);})->setToolTip(T("Переместить кадр на одну позицию раньше.","Move the frame one position earlier."));addButton(T("Вправо","Right"),[&]{move(1);})->setToolTip(T("Переместить кадр на одну позицию позже.","Move the frame one position later."));
    addButton(T("Удалить","Remove"),[&]{int row=list->currentRow();if(row<0)return;entries.erase(entries.begin()+row);refresh(row);});
    QTimer play;play.setSingleShot(true);
    QObject::connect(&play,&QTimer::timeout,&dialog,[&]{
        if(entries.empty())return;list->setCurrentRow((list->currentRow()+1)%int(entries.size()));
        if(current())play.start(int(current()->seconds*1000));
    });
    addButton(T("Копия","Duplicate"),[&]{
        if(!current()||entries.size()>=maxAnimationFrames)return;
        int n=list->currentRow();auto copy=entries[n];entries.insert(entries.begin()+n+1,copy);refresh(n+1);
    });
    addButton("▶ / ■",[&]{if(play.isActive())play.stop();else if(current())play.start(int(current()->seconds*1000));})->setToolTip(T("Запустить или остановить циклический просмотр кадров.","Play or stop the looping frame preview."));
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);root->addWidget(buttons);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    std::optional<Animation> result;
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
        std::set<QString> unique;
        for(const auto &e:entries)unique.insert(e.external.isEmpty()?store.imagePath(model,e.file):e.external);
        if(uint64_t(model.width)*model.height*4*unique.size()>maxAnimationBytes){QMessageBox::warning(&dialog,"PNG",T("Уменьшите размер источника или число кадров.","Reduce source size or frame count."));return;}
        if(entries.empty()){QMessageBox::warning(&dialog,"PNG",T("Добавьте хотя бы один кадр.","Add at least one frame."));return;}
        Animation clip;std::vector<std::string> imported;std::map<QString,std::string> cache;
        for(const auto &e:entries){
            auto file=e.file;
            if(!e.external.isEmpty()){if(!cache.count(e.external)){file=store.importPng(model,e.external);if(!file.empty()){imported.push_back(file);cache[e.external]=file;}}else file=cache[e.external];}
            if(file.empty()){
                for(const auto &f:imported)QFile::remove(store.imagePath(model,f));
                QMessageBox::warning(&dialog,"PNG",T("Не удалось прочитать кадр.","Cannot read frame."));return;
            }
            clip.push_back({file,e.seconds,e.items,e.offset});
        }
        result=std::move(clip);dialog.accept();
    });
    refresh(0);dialog.exec();live.stop();play.stop();QObject::disconnect(list,nullptr,&dialog,nullptr);return result;
}
}

