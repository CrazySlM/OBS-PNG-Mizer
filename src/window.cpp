// SPDX-License-Identifier: GPL-2.0-or-later
#include "window.hpp"
#include "help.hpp"
#include <QPainter>
#include <QMouseEvent>
#include <QPushButton>
#include <QDoubleSpinBox>
#include <QCheckBox>
#include <QFormLayout>
#include <QInputDialog>
#include <QMessageBox>
#include <QFileDialog>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QGridLayout>
#include <QGroupBox>
#include <QFileInfo>
#include <QSet>
#include <QLineEdit>
#include <QPixmap>
#include <QPolygonF>
#include <QDesktopServices>
#include <QUrl>
#include <QDir>
#include <QTextBrowser>
#include <QUuid>
#include <QShowEvent>
#include <QHideEvent>
namespace mizer {
namespace {
QString qs(const std::string&s){return QString::fromStdString(s);}
QPushButton* button(const QString &text,QLayout *layout,const std::function<void()> &fn){
    auto *b=new QPushButton(text);layout->addWidget(b);QObject::connect(b,&QPushButton::clicked,b,fn);return b;
}
QDoubleSpinBox* number(double val,double lo,double hi,double step,int decimals,const QString &suffix={}){
    auto *s=new QDoubleSpinBox;s->setRange(lo,hi);s->setDecimals(decimals);s->setSingleStep(step);s->setValue(val);s->setSuffix(suffix);s->setKeyboardTracking(false);return s;
}
QLabel* thumbnail(const Store &store,const Model &m,const std::string &file){
    auto *l=new QLabel;l->setFixedSize(54,54);l->setAlignment(Qt::AlignCenter);
    l->setStyleSheet("background:#16181c;border:1px solid #353943;border-radius:3px;");
    QPixmap image(store.imagePath(m,file));
    if(!file.empty()&&!image.isNull())l->setPixmap(image.scaled(50,50,Qt::KeepAspectRatio,Qt::SmoothTransformation));else l->setText("PNG");
    return l;
}
// Короткие подсказки рядом с каждой важной настройкой. FAQ объясняет весь процесс.
QLabel *question(const QString &tip){
    auto *q=new QLabel("?");q->setFixedSize(17,17);q->setAlignment(Qt::AlignCenter);
    q->setStyleSheet("background:#353a45;color:#d5dbe4;border-radius:8px;font-weight:bold;");
    q->setToolTip(tip);q->setCursor(Qt::WhatsThisCursor);return q;
}
QWidget *helpLabel(const QString &text,const QString &tip){
    auto *w=new QWidget;auto *l=new QHBoxLayout(w);l->setContentsMargins(0,0,0,0);l->setSpacing(5);
    auto *label=new QLabel(text);label->setWordWrap(true);l->addWidget(label);l->addWidget(question(tip));l->addStretch();
    return w;
}
QString selectPng(QWidget *p){return QFileDialog::getOpenFileName(p,"Выбрать изображение",{},"PNG (*.png)");}
}
MeterWidget::MeterWidget(QWidget*p):QWidget(p){setMinimumHeight(88);setMouseTracking(true);setToolTip("Двойной щелчок — новая метка. Перетащите метку мышью.");}
int MeterWidget::pixel(int v)const{return 20+int((width()-40)*(v+60)/60.);}
int MeterWidget::value(double x)const{return std::clamp(int(std::round((x-20)*60/std::max(1,width()-40)-60)),-60,0);}
void MeterWidget::paintEvent(QPaintEvent*){
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);p.setBrush(QColor("#383c43"));p.drawRoundedRect(QRectF(20,22,width()-40,13),3,3);
    p.setBrush(QColor("#6ab78b"));p.drawRoundedRect(QRectF(20,22,std::max(0,pixel(int(db))-20),13),3,3);
    for(int i=0;i<int(marks.size());++i){
        int v=i==dragging?proposed:marks[size_t(i)],x=pixel(v);
        QColor color=i==selected?QColor("#e6b36b"):i==level?QColor("#75dba0"):QColor("#a1a7b2");
        p.setPen(QPen(color,2));p.drawLine(x,12,x,45);p.setBrush(color);
        p.drawPolygon(QPolygonF{QPointF(x-5,45),QPointF(x+5,45),QPointF(x,51)});
        if(i==selected||marks.size()<9)p.drawText(QRect(x-22,52,44,18),Qt::AlignCenter,QString::number(v));
    }
    p.setPen(QColor("#a1a7b2"));p.drawText(QRect(0,70,width(),16),Qt::AlignCenter,"−60 дБ     •     Двойной щелчок: добавить     •     0 дБ");
}
void MeterWidget::mousePressEvent(QMouseEvent*e){
    if(e->button()!=Qt::LeftButton||marks.empty())return;
    int best=0;
    for(int i=1;i<int(marks.size());++i)if(std::abs(pixel(marks[size_t(i)])-e->position().x())<std::abs(pixel(marks[size_t(best)])-e->position().x()))best=i;
    if(std::abs(pixel(marks[size_t(best)])-e->position().x())>10)return;
    if(selectMark)selectMark(best);
    if(best){dragging=best;proposed=marks[size_t(best)];}
}
void MeterWidget::mouseMoveEvent(QMouseEvent*e){
    if(dragging<=0)return;
    proposed=std::clamp(value(e->position().x()),marks[size_t(dragging-1)]+1,dragging+1<int(marks.size())?marks[size_t(dragging+1)]-1:0);update();
}
void MeterWidget::mouseReleaseEvent(QMouseEvent*){
    if(dragging>0){int i=dragging;dragging=-1;if(moveMark&&proposed!=marks[size_t(i)])moveMark(i,proposed);update();}
}
void MeterWidget::mouseDoubleClickEvent(QMouseEvent*e){dragging=-1;if(addMark)addMark(value(e->position().x()));}
void PreviewWidget::paintEvent(QPaintEvent*){
    QPainter p(this);p.fillRect(rect(),QColor("#15171b"));p.setRenderHint(QPainter::SmoothPixmapTransform);
    const int size=std::min(width(),height());
    const QRect r((width()-size)/2,(height()-size)/2,size,size);
    for(int y=r.top();y<r.bottom();y+=16)for(int x=r.left();x<r.right();x+=16)
        if(((x-r.left())/16+(y-r.top())/16)%2==0)p.fillRect(QRect(x,y,std::min(16,r.right()-x+1),std::min(16,r.bottom()-y+1)),QColor("#20232a"));
    if(data.image.isNull()){p.setPen(QColor("#9199a5"));p.drawText(rect(),Qt::AlignCenter,"Добавьте основное PNG");return;}
    p.save();p.setClipRect(r);p.translate(r.center().x()+data.frame.dx*size/512.,r.bottom()+data.frame.dy*size/512.);
    p.scale(data.frame.scale,data.frame.scale);p.drawImage(QRectF(-size/2.,-size,size,size),data.image);p.restore();
}
Window::Window(Engine &e,Store s,QWidget *parent):QWidget(parent),engine(e),store(std::move(s)),hotkeys(e){
    setWindowTitle("OBS-PNG-Mizer  ·  0.6");resize(600,720);setMinimumSize(260,280);
    setStyleSheet(R"(QDialog,QWidget{background:#202328;color:#e5e7eb;} QLineEdit,QComboBox,QSpinBox,QDoubleSpinBox,QPushButton{background:#30343b;border:1px solid #484e58;border-radius:4px;padding:5px;} QPushButton:hover{background:#414650;} QPushButton:disabled{color:#666;} QGroupBox{border:1px solid #414650;border-radius:5px;margin-top:12px;padding-top:10px;} QGroupBox::title{subcontrol-origin:margin;left:10px;} QTabBar::tab{padding:9px 16px;background:#2c3036;} QTabBar::tab:selected{background:#414650;} QScrollArea{border:none;})");
    auto *root=new QVBoxLayout(this);root->setContentsMargins(6,6,6,6);root->setSpacing(6);
    auto *top=new QHBoxLayout;root->addLayout(top);
    top->addWidget(new QLabel("Модель"));modelBox=new QComboBox;top->addWidget(modelBox,1);
    top->addWidget(question("Переключение модели меняет все PNG и индивидуальные настройки громкости. Источник в OBS остаётся прежним."));
    previewToggle=new QCheckBox("Предпросмотр");previewToggle->setChecked(true);root->addWidget(previewToggle);
    preview=new PreviewWidget;preview->setMinimumHeight(150);preview->setMaximumHeight(200);root->addWidget(preview);
    status=new QLabel;status->setWordWrap(true);root->addWidget(status);
    pages=new QTabWidget;root->addWidget(pages,1);
    auto *settingsScroll=new QScrollArea;settingsScroll->setWidgetResizable(true);pages->addTab(settingsScroll,"Настройки");
    auto *settingsBody=new QWidget;auto *settings=new QVBoxLayout(settingsBody);settingsScroll->setWidget(settingsBody);
    auto *actions=new QGridLayout;settings->addLayout(actions);
    auto addAction=[this,actions](QString label,int row,int col,std::function<void()> callback){
        auto *b=new QPushButton(label);actions->addWidget(b,row,col);connect(b,&QPushButton::clicked,this,callback);
    };
    addAction("+ Создать",0,0,[this]{addModel();});addAction("Копия",0,1,[this]{duplicateModel();});
    addAction("Имя",1,0,[this]{renameModel();});addAction("Удалить",1,1,[this]{deleteModel();});
    settings->addWidget(helpLabel("Аудиоисточник OBS","Выберите микрофон или Voicemeeter из микшера OBS. Если его нет в списке, нажмите обновить."));
    audioBox=new QComboBox;settings->addWidget(audioBox);
    button("Обновить аудиоисточники",settings,[this]{refreshAudio();engine.reconnectAudio();});
    button("Открыть папку модели",settings,[this]{QDesktopServices::openUrl(QUrl::fromLocalFile(store.directory(model())));});
    settings->addWidget(helpLabel("Шкала громкости","Слева тишина −60 дБ, справа максимальный сигнал 0 дБ. Активируется самый высокий достигнутый порог. Двойной щелчок добавляет метку; зажмите и перетащите её."));
    meter=new MeterWidget;settings->addWidget(meter);
    auto *bar=new QHBoxLayout;settings->addLayout(bar);
    button("+ Метка",bar,[this]{addLevel(int(meter->db));});button("Удалить метку",bar,[this]{removeLevel();});
    auto *body=new QWidget;editorLayout=new QVBoxLayout(body);editorLayout->setContentsMargins(0,0,0,0);settings->addWidget(body);settings->addStretch();
    auto *emotionScroll=new QScrollArea;emotionScroll->setWidgetResizable(true);pages->addTab(emotionScroll,"Эмоции");
    auto *emotionBody=new QWidget;emotionLayout=new QVBoxLayout(emotionBody);emotionScroll->setWidget(emotionBody);
    button("+ Эмоция",emotionLayout,[this]{addEmotion();});
    button("Сбросить эмоцию",emotionLayout,[this]{engine.clearEmotion();});
    emotionLayout->addWidget(helpLabel("Горячие клавиши OBS","Откройте Настройки OBS → Горячие клавиши. В поиске введите PNG-Mizer. Сочетания сохраняет OBS в текущем профиле. Эмоции другой модели не активируются."));
    auto *faq=new QTextBrowser;faq->setOpenExternalLinks(false);faq->setHtml(QString::fromUtf8(faqHtml));pages->addTab(faq,"FAQ");
    connect(previewToggle,&QCheckBox::toggled,this,[this](bool on){preview->setVisible(on);updateActivity();});
    connect(pages,&QTabWidget::currentChanged,this,[this](int){updateActivity();});
    meter->selectMark=[this](int n){mark=n;refreshMarks();refreshEditor();};
    meter->addMark=[this](int n){addLevel(n);};meter->moveMark=[this](int n,int d){moveLevel(n,d);};
    connect(modelBox,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int i){if(i>=0)activate(i);});
    connect(audioBox,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int i){if(i>=0){model().audioUuid=audioBox->itemData(i).toString().toStdString();save();}});
    models=store.loadAll();
    if(models.empty()){models.push_back(store.create("Новая модель"));store.save(models.front());}
    const auto active=store.active();
    for(size_t i=0;i<models.size();++i)if(models[i].id==active)index=int(i);
    refreshModels();activate(index);
    uiTimer.setInterval(33);connect(&uiTimer,&QTimer::timeout,this,[this]{updatePreview();});
    reconnectTimer.setInterval(1000);connect(&reconnectTimer,&QTimer::timeout,this,[this]{engine.reconnectAudio();});reconnectTimer.start();
}
Window::~Window(){uiTimer.stop();reconnectTimer.stop();engine.previewOpen=false;}
void Window::showEvent(QShowEvent*e){QWidget::showEvent(e);refreshAudio();updateActivity();}
void Window::hideEvent(QHideEvent*e){QWidget::hideEvent(e);uiTimer.stop();engine.previewOpen=false;engine.reconnectAudio();}
void Window::updateActivity(){
    const bool needed=isVisible()&&(previewToggle->isChecked()||pages->currentIndex()!=2);
    engine.previewOpen=needed;
    if(needed)uiTimer.start();else uiTimer.stop();
    engine.reconnectAudio();
}
void Window::refreshModels(){
    QSignalBlocker block(modelBox);modelBox->clear();
    for(auto &m:models)modelBox->addItem(qs(m.name));modelBox->setCurrentIndex(index);
}
void Window::refreshAudio(){
    QSignalBlocker block(audioBox);audioBox->clear();audioBox->addItem("Не выбран",QString());
    QSet<QString> seen;
    struct Data{QComboBox *box;QSet<QString>*seen;};Data enumData{audioBox,&seen};
    auto add=[](void *ptr,obs_source_t *s)->bool{
        auto &d=*static_cast<Data*>(ptr);
        if(!(obs_source_get_output_flags(s)&OBS_SOURCE_AUDIO))return true;
        const auto uuid=QString::fromUtf8(obs_source_get_uuid(s));
        if(!d.seen->contains(uuid)){d.seen->insert(uuid);d.box->addItem(QString::fromUtf8(obs_source_get_name(s)),uuid);}
        return true;
    };
    obs_enum_sources(add,&enumData);
    for(uint32_t i=0;i<MAX_CHANNELS;++i){auto *s=obs_get_output_source(i);if(s){add(&enumData,s);obs_source_release(s);}}
    int idx=audioBox->findData(qs(model().audioUuid));
    if(idx<0&&!model().audioUuid.empty()){audioBox->addItem("Источник отсутствует",qs(model().audioUuid));idx=audioBox->count()-1;}
    audioBox->setCurrentIndex(std::max(0,idx));
}
void Window::refreshMarks(){
    meter->marks.clear();for(auto &l:model().levels)meter->marks.push_back(l.db);
    meter->selected=mark;meter->update();
}
void Window::save(){
    if(!store.save(model())||!store.saveActive(model().id)){status->setText("Не удалось сохранить настройки");blog(LOG_WARNING,"[OBS-PNG-Mizer] Save failed");return;}
    engine.setModel(model(),store.directory(model())+"/Images");
    hotkeys.sync(models);
}
void Window::activate(int i){
    if(i<0||i>=int(models.size()))return;
    index=i;mark=0;refreshModels();refreshAudio();refreshMarks();refreshEditor();refreshEmotions();save();
}
void Window::addModel(){
    bool ok=false;auto name=QInputDialog::getText(this,"Новая модель","Название",QLineEdit::Normal,"Новая модель",&ok).trimmed();
    if(ok&&!name.isEmpty()){models.push_back(store.create(name));activate(int(models.size())-1);}
}
void Window::renameModel(){
    bool ok=false;auto name=QInputDialog::getText(this,"Название","Название",QLineEdit::Normal,qs(model().name),&ok).trimmed();
    if(ok&&!name.isEmpty()){model().name=name.toStdString();refreshModels();save();}
}
void Window::duplicateModel(){
    Model copy; if(store.duplicate(model(),copy,qs(model().name)+" — копия")){models.push_back(copy);activate(int(models.size())-1);}
    else QMessageBox::warning(this,"Ошибка","Не удалось скопировать модель.");
}
void Window::deleteModel(){
    if(QMessageBox::question(this,"Удалить модель","Удалить модель и её локальные копии PNG?")!=QMessageBox::Yes)return;
    if(!store.remove(model())){QMessageBox::warning(this,"Ошибка","Не удалось удалить папку.");return;}
    models.erase(models.begin()+index);
    if(models.empty())models.push_back(store.create("Новая модель"));
    activate(std::min(index,int(models.size())-1));
}
void Window::addLevel(int db){
    auto &levels=model().levels;db=std::clamp(db,-59,0);
    while(db<0&&std::any_of(levels.begin(),levels.end(),[db](auto &l){return l.db==db;}))++db;
    if(std::any_of(levels.begin(),levels.end(),[db](auto &l){return l.db==db;})){
        db=-59;while(db<=0&&std::any_of(levels.begin(),levels.end(),[db](auto &l){return l.db==db;}))++db;
        if(db>0)return; // все уникальные значения с шагом 1 дБ заняты
    }
    auto it=std::lower_bound(levels.begin(),levels.end(),db,[](auto &l,int d){return l.db<d;});
    mark=int(it-levels.begin());Level l;l.db=db;levels.insert(it,l);refreshMarks();refreshEditor();save();
}
void Window::removeLevel(){if(!mark)return;auto &l=model().levels;l.erase(l.begin()+mark);mark=std::max(0,mark-1);refreshMarks();refreshEditor();save();}
void Window::moveLevel(int i,int db){if(i<=0||i>=int(model().levels.size()))return;model().levels[size_t(i)].db=db;mark=i;refreshMarks();refreshEditor();save();}
void Window::importBase(){
    auto path=selectPng(this);if(path.isEmpty())return;
    auto name=store.importPng(model(),path);if(name.empty()){QMessageBox::warning(this,"PNG","Не удалось прочитать изображение.");return;}
    level().image=name;refreshEditor();save();
}
void Window::addIdle(){
    auto path=selectPng(this);if(path.isEmpty())return;
    auto name=store.importPng(model(),path);if(name.empty()){QMessageBox::warning(this,"PNG","Не удалось прочитать изображение.");return;}
    Idle idle;idle.image=name;level().idle.push_back(idle);refreshEditor();save();
}
void Window::refreshEditor(){
    if(editor){
        // Старые поля не должны сохранять данные уже выбранной новой модели.
        for(auto *child:editor->findChildren<QObject*>())QObject::disconnect(child,nullptr,this,nullptr);
        editorLayout->removeWidget(editor);editor->hide();editor->deleteLater();
    }
    editor=new QWidget;editorLayout->addWidget(editor);auto *layout=new QVBoxLayout(editor);
    auto *tabs=new QTabWidget;layout->addWidget(tabs);
    auto *voice=new QWidget;auto *vl=new QVBoxLayout(voice);tabs->addTab(voice,"Голос и IDLE");
    auto *caption=new QLabel(mark?QString("Порог %1 дБ").arg(level().db):"Молчание (базовое состояние)");vl->addWidget(caption);
    auto *base=new QHBoxLayout;vl->addLayout(base);base->addWidget(thumbnail(store,model(),level().image));base->addWidget(helpLabel("Основное PNG","Картинка отображается, пока активна эта метка и не воспроизводится IDLE или эмоция."),1);button("Выбрать PNG",base,[this]{importBase();});
    vl->addWidget(helpLabel("IDLE · от/до и длительность (сек.)","Например, от 3 до 7 с: картинка появляется случайно через 3–7 секунд. Длительность 0,12 с — моргание на 120 мс. IDLE прерывается при смене уровня."));
    for(size_t n=0;n<level().idle.size();++n){
        auto &i=level().idle[n];auto *row=new QHBoxLayout;vl->addLayout(row);
        row->addWidget(thumbnail(store,model(),i.image));auto *enabled=new QCheckBox;enabled->setChecked(i.enabled);row->addWidget(enabled);
        auto *a=number(i.minSeconds,.01,86400,.1,2),*b=number(i.maxSeconds,.01,86400,.1,2),*d=number(i.duration,.01,86400,.01,2);
        a->setToolTip("Минимальный интервал в секундах");b->setToolTip("Максимальный интервал в секундах");d->setToolTip("Длительность показа в секундах");
        row->addWidget(a);row->addWidget(b);row->addWidget(d);
        connect(enabled,&QCheckBox::toggled,this,[this,n](bool v){level().idle[n].enabled=v;save();});
        connect(a,&QDoubleSpinBox::editingFinished,this,[this,n,a,b]{auto &i=level().idle[n];i.minSeconds=a->value();i.maxSeconds=std::max(i.minSeconds,b->value());b->setValue(i.maxSeconds);save();});
        connect(b,&QDoubleSpinBox::editingFinished,this,[this,n,a,b]{auto &i=level().idle[n];i.maxSeconds=b->value();i.minSeconds=std::min(i.maxSeconds,a->value());a->setValue(i.minSeconds);save();});
        connect(d,&QDoubleSpinBox::editingFinished,this,[this,n,d]{level().idle[n].duration=d->value();save();});
        button("Удалить",row,[this,n]{auto &v=level().idle;v.erase(v.begin()+n);refreshEditor();save();});
    }
    button("+ IDLE",vl,[this]{addIdle();});vl->addStretch();
    auto *settings=new QWidget;auto *form=new QFormLayout(settings);tabs->addTab(settings,"Громкость и движение");
    auto field=[this,form](QString title,double &target,double lo,double hi,double step,int decimals,QString suffix,QString tip){
        auto *w=number(target,lo,hi,step,decimals,suffix);form->addRow(helpLabel(title,tip),w);
        connect(w,&QDoubleSpinBox::editingFinished,this,[this,w,p=&target]{*p=w->value();save();});
    };
    auto toggle=[this,form](QString title,bool &target,QString tip){
        auto *w=new QCheckBox;w->setChecked(target);form->addRow(helpLabel(title,tip),w);
        connect(w,&QCheckBox::toggled,this,[this,p=&target](bool v){*p=v;save();});
    };
    auto &m=model();auto &e=m.effects;
    field("Сглаживание",m.smooth,0,2,.01,2," с","Смягчает спад громкости. Чем больше, тем плавнее реакция на уменьшение звука.");
    field("Задержка спада",m.release,0,3,.01,2," с","Сколько ждать перед переходом к более тихой метке. Не влияет на повышение громкости.");
    field("Гистерезис",m.hysteresis,0,10,.5,1," дБ","Дополнительный запас ниже текущей метки, чтобы картинка не переключалась туда-сюда у границы.");
    toggle("Дыхание",e.breath,"Плавно увеличивает и уменьшает масштаб PNG относительно нижнего края.");
    field("Амплитуда дыхания",e.breathPercent,0,5,.1,1," %","Максимальное увеличение размера персонажа.");
    field("Период дыхания",e.breathPeriod,1,10,.1,1," с","Продолжительность полного вдоха и выдоха.");
    const QString modeTip="Постоянное — эффект работает в тишине; при разговоре — после первой голосовой метки; по громкости — усиливается при более громком голосе.";
    auto *breathMode=new QComboBox;breathMode->addItems({"Постоянное","При разговоре","По громкости"});breathMode->setCurrentIndex(e.breathMode);
    form->addRow(helpLabel("Режим дыхания",modeTip),breathMode);
    connect(breathMode,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int v){model().effects.breathMode=v;save();});
    toggle("Дрожание",e.shake,"Небольшое синусоидальное смещение PNG. Изображения не перерисовываются.");
    field("Амплитуда дрожания",e.shakePixels,0,15,1,1," px","Максимальное смещение в пикселях холста 512×512.");
    field("Частота дрожания",e.shakeHz,1,30,1,1," Гц","Число колебаний в секунду; для мягкого эффекта начните с 5–8 Гц.");
    auto *mode=new QComboBox;mode->addItems({"Постоянное","При разговоре","По громкости"});mode->setCurrentIndex(e.shakeMode);form->addRow(helpLabel("Режим дрожания",modeTip),mode);
    connect(mode,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int v){model().effects.shakeMode=v;save();});
}
void Window::addEmotion(){
    bool ok=false;
    const auto name=QInputDialog::getText(this,"Новая эмоция","Название",QLineEdit::Normal,"Эмоция",&ok).trimmed();
    if(!ok||name.isEmpty())return;
    const auto path=selectPng(this);if(path.isEmpty())return;
    const auto file=store.importPng(model(),path);
    if(file.empty()){QMessageBox::warning(this,"PNG","Не удалось прочитать изображение.");return;}
    model().emotions.push_back({QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString(),name.toStdString(),file,0});
    refreshEmotions();save();
}
void Window::refreshEmotions(){
    emotionButtons.clear();
    if(emotionPanel){
        for(auto *child:emotionPanel->findChildren<QObject*>())QObject::disconnect(child,nullptr,this,nullptr);
        emotionLayout->removeWidget(emotionPanel);emotionPanel->hide();emotionPanel->deleteLater();
    }
    emotionPanel=new QWidget;emotionLayout->addWidget(emotionPanel);
    auto *list=new QVBoxLayout(emotionPanel);list->setContentsMargins(0,0,0,0);
    if(model().emotions.empty())list->addWidget(new QLabel("Пока нет эмоций. Нажмите «+ Эмоция»."));
    for(size_t n=0;n<model().emotions.size();++n){
        const auto &em=model().emotions[n];
        auto *card=new QGroupBox;auto *layout=new QVBoxLayout(card);list->addWidget(card);
        auto *row=new QHBoxLayout;layout->addLayout(row);row->addWidget(thumbnail(store,model(),em.image));
        auto *activateButton=new QPushButton(qs(em.name));activateButton->setCheckable(true);row->addWidget(activateButton,1);
        emotionButtons.emplace(em.id,activateButton);
        connect(activateButton,&QPushButton::clicked,this,[this,id=em.id]{engine.triggerEmotion(model().id,id);});
        auto *settings=new QFormLayout;layout->addLayout(settings);
        auto *duration=number(em.duration,0,3600,.1,2," с");
        settings->addRow(helpLabel("Длительность","0 — до повторного нажатия или сброса. Больше 0 — автоматический возврат к голосовому PNG через указанное время."),duration);
        connect(duration,&QDoubleSpinBox::editingFinished,this,[this,n,duration]{model().emotions[n].duration=duration->value();save();});
        auto *actions=new QHBoxLayout;layout->addLayout(actions);
        button("Имя",actions,[this,n]{
            bool ok=false;auto name=QInputDialog::getText(this,"Имя эмоции","Название",QLineEdit::Normal,qs(model().emotions[n].name),&ok).trimmed();
            if(ok&&!name.isEmpty()){model().emotions[n].name=name.toStdString();refreshEmotions();save();}
        });
        button("PNG",actions,[this,n]{
            auto path=selectPng(this);if(path.isEmpty())return;
            auto file=store.importPng(model(),path);if(file.empty()){QMessageBox::warning(this,"PNG","Не удалось прочитать изображение.");return;}
            model().emotions[n].image=file;refreshEmotions();save();
        });
        button("Удалить",actions,[this,n]{
            auto &v=model().emotions;v.erase(v.begin()+n);refreshEmotions();save();
        });
    }
    list->addStretch();
}
void Window::updatePreview(){
    preview->data=engine.preview();if(preview->isVisible())preview->update();
    for(auto &[id,b]:emotionButtons)if(b->isChecked()!=(id==preview->data.frame.emotionId)){QSignalBlocker guard(b);b->setChecked(id==preview->data.frame.emotionId);}
    meter->db=preview->data.frame.db;meter->level=int(preview->data.frame.level);if(meter->isVisible())meter->update();
    status->setText(QString("%1 дБ  ·  %2 PNG / %2 МиБ%3").arg(meter->db,0,'f',1).arg(qulonglong(preview->data.textures)).arg(preview->data.loading?"\nЗагрузка модели…":""));
}
}
