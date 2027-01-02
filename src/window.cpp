// SPDX-License-Identifier: GPL-2.0-or-later
#include <QFile>
#include <QKeyEvent>
#include <QFocusEvent>
#include <QTimer>
#include "window.hpp"
#include "assets.hpp"
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QDialogButtonBox>
#include <QDialog>
#include <QFileInfo>
#include <QMenu>
#include "help.hpp"
#include "animation_dialog.hpp"
#include "i18n.hpp"
#include "updates.hpp"
#include <QPainter>
#include <QMouseEvent>
#include <QWheelEvent>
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
#include <QTabBar>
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
#include <QImageReader>
#include <QUuid>
#include <QShowEvent>
#include <QHideEvent>
#include <QEnterEvent>
#include <QScreen>
#include <QGuiApplication>
#include <QCursor>
#include <QCloseEvent>
#include <QApplication>
#include "outputs.hpp"
#include <QSettings>
#include <QShortcut>
#include <QSlider>
namespace mizer {
// One absolute dB palette for every model, marker and live/test meter.
static QString levelColor(double db){
    const QColor stops[]={QColor("#76a9fa"),QColor("#4fd1c5"),QColor("#82d173"),QColor("#f5b05b"),QColor("#f2798a")};
    const double position=(std::clamp(db,-60.,0.)+60.)/15.;
    const int segment=std::min(3,int(position));
    const double t=position-segment;
    const auto &a=stops[segment],&b=stops[segment+1];
    auto blend=[t](int x,int y){return int(std::round(x+(y-x)*t));};
    return QColor(blend(a.red(),b.red()),blend(a.green(),b.green()),blend(a.blue(),b.blue())).name();
}
namespace {
QString qs(const std::string&s){return QString::fromStdString(s);}
// Колесо мыши прокручивает страницу даже над полем ввода; менять значение можно
// стрелками самого поля, клавиатурой или явным выбором из списка.
template<class Control>
class ScrollSafe final : public Control {
public:
    using Control::Control;
protected:
    void wheelEvent(QWheelEvent *event) override {event->ignore();}
};

class EditorTabs final : public QTabWidget {
public:
    EditorTabs(){setTabBar(new ScrollSafe<QTabBar>);}
};
QPushButton* button(const QString &text,QLayout *layout,const std::function<void()> &fn){
    auto *b=new QPushButton(text);layout->addWidget(b);QObject::connect(b,&QPushButton::clicked,b,fn);return b;
}
QDoubleSpinBox* number(double val,double lo,double hi,double step,int decimals,const QString &suffix={}){
    auto *s=new ScrollSafe<QDoubleSpinBox>;s->setRange(lo,hi);s->setDecimals(decimals);s->setSingleStep(step);s->setValue(val);s->setSuffix(suffix);s->setKeyboardTracking(false);return s;
}
// Приглушённый текст (не disabled): унаследованное поле можно редактировать сразу.
void inheritedStyle(QWidget *w,bool inherited){
    w->setStyleSheet(inherited?"color:#9ca3af;":"");
    // Retain the actual control help when switching between shared and custom values.
    if(!w->property("baseHelp").isValid())w->setProperty("baseHelp",w->toolTip());
    const auto base=w->property("baseHelp").toString();
    w->setToolTip(inherited?base+(base.isEmpty()?QString():QString("\n"))+T("Используются общие настройки","Using shared settings"):base);
}
class EmotionDock final:public QWidget {
public:
    QTimer timer;
    explicit EmotionDock(){timer.setInterval(200);}
protected:
    void showEvent(QShowEvent *event)override{QWidget::showEvent(event);timer.start();}
    void hideEvent(QHideEvent *event)override{QWidget::hideEvent(event);timer.stop();}
};
QLabel* thumbnail(const Store &store,const Model &m,const std::string &file){
    auto *l=new QLabel;l->setFixedSize(44,44);l->setAlignment(Qt::AlignCenter);
    l->setStyleSheet("background:#16181c;border:1px solid #353943;border-radius:3px;");
    QPixmap image(store.imagePath(m,file));
    if(!file.empty()&&!image.isNull())l->setPixmap(image.scaled(40,40,Qt::KeepAspectRatio,Qt::SmoothTransformation));else l->setText("PNG");
    return l;
}
// Собственное всплывающее окно: без задержек и таймеров QToolTip.
class InstantHelp final:public QLabel {
public:
    explicit InstantHelp(const QString &tip):QLabel("?"),text(tip.trimmed()){
        setFixedSize(17,17);setAlignment(Qt::AlignCenter);setCursor(Qt::WhatsThisCursor);
        setFocusPolicy(Qt::StrongFocus);
        setStyleSheet("QLabel{background:#353a45;color:#d5dbe4;border:1px solid transparent;border-radius:8px;font-weight:bold;} QLabel:focus{border-color:#adc8ff;}");
        setAccessibleName(T("Подсказка","Help"));setAccessibleDescription(text);setObjectName("instantHelp");
    }
protected:
    void enterEvent(QEnterEvent *event)override{
        QLabel::enterEvent(event);showHelp();
    }
    void focusInEvent(QFocusEvent *event)override{QLabel::focusInEvent(event);showHelp();}
    void focusOutEvent(QFocusEvent *event)override{hideHelp();QLabel::focusOutEvent(event);}
    void mousePressEvent(QMouseEvent *event)override{if(event->button()==Qt::LeftButton){setFocus(Qt::MouseFocusReason);showHelp();}QLabel::mousePressEvent(event);}
    void keyPressEvent(QKeyEvent *event)override{
        if(event->key()==Qt::Key_Escape){hideHelp();event->accept();return;}
        if(event->key()==Qt::Key_F1||event->key()==Qt::Key_Space||event->key()==Qt::Key_Return){showHelp();event->accept();return;}
        QLabel::keyPressEvent(event);
    }
    void leaveEvent(QEvent *event)override{hideHelp();QLabel::leaveEvent(event);}
    void hideEvent(QHideEvent *event)override{hideHelp();QLabel::hideEvent(event);}
private:
    void hideHelp(){if(popup)popup->hide();}
    void showHelp(){
        if(!isVisible())return;
        if(!popup){
            popup=new QLabel(text,this,Qt::ToolTip|Qt::FramelessWindowHint);
            popup->setAttribute(Qt::WA_ShowWithoutActivating);popup->setAttribute(Qt::WA_TransparentForMouseEvents);
            popup->setTextFormat(Qt::PlainText);popup->setWordWrap(true);
            popup->setStyleSheet("QLabel{background:#30343b;color:#e5e7eb;padding:8px;border:1px solid #646c79;border-radius:4px;font-weight:normal;}");
            popup->setObjectName("helpPopup");popup->ensurePolished();
            auto *screen=QGuiApplication::screenAt(mapToGlobal(rect().center()));
            const int widthPx=screen?std::min(320,screen->availableGeometry().width()):320;
            const auto bounds=popup->fontMetrics().boundingRect(QRect(0,0,widthPx-28,10000),
                Qt::TextWordWrap|Qt::AlignLeft,text);
            popup->setFixedSize(widthPx,std::max(bounds.height()+26,popup->heightForWidth(widthPx)));
        }
        auto pos=mapToGlobal(QPoint(width()+6,height()+4));
        if(auto *screen=QGuiApplication::screenAt(mapToGlobal(rect().center()))){
            const auto bounds=screen->availableGeometry();
            pos.setX(std::max(bounds.left(),std::min(pos.x(),bounds.right()-popup->width()+1)));
            if(pos.y()+popup->height()>bounds.bottom()+1)pos.setY(mapToGlobal(QPoint(0,0)).y()-popup->height()-4);
            pos.setY(std::max(bounds.top(),std::min(pos.y(),bounds.bottom()-popup->height()+1)));
        }
        popup->move(pos);popup->show();
    }
    QString text;
    QLabel *popup=nullptr;
};
QLabel *question(const QString &tip){return new InstantHelp(tip);}
QWidget *helpLabel(const QString &text,const QString &tip){
    auto *w=new QWidget;auto *l=new QHBoxLayout(w);l->setContentsMargins(0,0,0,0);l->setSpacing(5);
    auto *label=new QLabel(text);label->setWordWrap(true);label->setToolTip(tip);label->setAccessibleDescription(tip);
    l->addWidget(label,1);if(!tip.trimmed().isEmpty())l->addWidget(question(tip),0,Qt::AlignVCenter);
    return w;
}
QString selectMedia(QWidget *p){return QFileDialog::getOpenFileName(p,T("Выбрать PNG или GIF","Choose PNG or GIF"),{},"PNG/GIF (*.png *.gif)");}
bool importMedia(QWidget *parent,const Store &store,const Model &model,const QString &path,std::string &image,Animation &clip){
    if(path.isEmpty())return false;
    if(QFileInfo(path).suffix().compare("gif",Qt::CaseInsensitive)==0){
        clip=store.importGif(model,path);
        if(!clip.empty()){image=clip.front().image;return true;}
        QMessageBox::warning(parent,"GIF",T("Не удалось импортировать GIF. Максимум 180 кадров и 256 MiB декодированных изображений или текстур. Проверьте поддержку GIF в Qt.","Cannot import GIF. Limit: 180 frames and 256 MiB decoded images or textures. Check Qt GIF support."));return false;
    }
    image=store.importPng(model,path);clip.clear();
    if(!image.empty())return true;
    QMessageBox::warning(parent,"PNG",T("Не удалось прочитать изображение.","Could not read the image."));return false;
}
}
MeterWidget::MeterWidget(QWidget*p):QWidget(p){setMinimumHeight(84);setMouseTracking(true);setToolTip(T("Двойной щелчок — новая метка. Перетащите метку мышью.","Double-click to add a marker. Drag a marker to move it."));}
int MeterWidget::pixel(int v)const{return 20+int((width()-40)*(v+60)/60.);}
int MeterWidget::value(double x)const{return std::clamp(int(std::round((x-20)*60/std::max(1,width()-40)-60)),-60,0);}
void MeterWidget::paintEvent(QPaintEvent*){
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);p.setBrush(QColor("#383c43"));p.drawRoundedRect(QRectF(20,22,width()-40,13),3,3);
    p.setBrush(QColor(levelColor(db)));p.drawRoundedRect(QRectF(20,22,std::max(0.,(width()-40)*(std::clamp(double(db),-60.,0.)+60.)/60.),13),3,3);
    std::vector<QRect> occupied;
    auto caption=[&](int i){
        const int v=i==dragging?proposed:marks[size_t(i)],x=pixel(v);
        const QRect area(x-22,52,44,18);
        for(const auto &r:occupied)if(r.intersects(area))return;
        occupied.push_back(area);p.setPen(i==selected?QColor("#ffffff"):QColor("#bdcad9"));
        p.drawText(area,Qt::AlignCenter,QString::number(v));
    };
    for(int i=0;i<int(marks.size());++i){
        int v=i==dragging?proposed:marks[size_t(i)],x=pixel(v);
        QColor color(levelColor(v));

        p.setPen(QPen(color,i==selected?3:2));p.drawLine(x,12,x,45);p.setBrush(color);
        p.setPen(i==selected?QColor("#ffffff"):color);
        p.drawPolygon(QPolygonF{QPointF(x-5,45),QPointF(x+5,45),QPointF(x,51)});
        if(i==level){p.setPen(QPen(color,2));p.setBrush(Qt::NoBrush);p.drawEllipse(QPointF(x,7),3,3);}
    }
    if(selected>=0&&size_t(selected)<marks.size())caption(selected);
    if(!marks.empty()){caption(0);if(marks.size()>1)caption(int(marks.size())-1);}
    for(int i=1;i+1<int(marks.size());++i)if(i!=selected)caption(i);
    p.setPen(QColor("#a1a7b2"));p.drawText(QRect(0,68,width(),16),Qt::AlignCenter,inherited?T("Общие метки · редактируются мышью","Shared markers · editable"):T("−60 дБ   ·   Двойной щелчок: добавить   ·   0 дБ","−60 dB   ·   Double-click to add   ·   0 dB"));
}
void MeterWidget::mousePressEvent(QMouseEvent*e){
    if(e->button()!=Qt::LeftButton||marks.empty())return;
    int best=0;
    for(int i=1;i<int(marks.size());++i)if(std::abs(pixel(marks[size_t(i)])-e->position().x())<std::abs(pixel(marks[size_t(best)])-e->position().x()))best=i;
    if(std::abs(pixel(marks[size_t(best)])-e->position().x())>10)return;
    if(selectMark)selectMark(best);
    if(best&&editable){dragging=best;proposed=marks[size_t(best)];}
}
void MeterWidget::mouseMoveEvent(QMouseEvent*e){
    if(dragging<=0)return;
    proposed=std::clamp(value(e->position().x()),-59,0);update();
}
void MeterWidget::mouseReleaseEvent(QMouseEvent*){
    if(dragging>0){int i=dragging;dragging=-1;if(moveMark&&proposed!=marks[size_t(i)])moveMark(i,proposed);update();}
}
void MeterWidget::mouseDoubleClickEvent(QMouseEvent*e){dragging=-1;if(editable&&addMark)addMark(value(e->position().x()));}
void PreviewWidget::keyPressEvent(QKeyEvent *e){
    int dx=(e->key()==Qt::Key_Right)-(e->key()==Qt::Key_Left);
    int dy=(e->key()==Qt::Key_Down)-(e->key()==Qt::Key_Up);
    if(drag&&(dx||dy)){
        int step=e->modifiers().testFlag(Qt::ShiftModifier)?10:1;
        drag(dx*step,dy*step,false);drag(0,0,true);
    }else QWidget::keyPressEvent(e);
}
void PreviewWidget::mousePressEvent(QMouseEvent *e){start=e->position();}
void PreviewWidget::mouseMoveEvent(QMouseEvent *e){
    if(!drag||!(e->buttons()&Qt::LeftButton))return;
    auto delta=e->position()-start;start=e->position();
    const double ratio=zoom*std::min(double(width())/data.width,double(height())/data.height);
    if(ratio>0)drag(delta.x()/ratio,delta.y()/ratio,false);
}
void PreviewWidget::mouseReleaseEvent(QMouseEvent*){if(drag)drag(0,0,true);}
void PreviewWidget::paintEvent(QPaintEvent*){
    const auto &data=compare?previous:this->data;
    QPainter p(this);p.fillRect(rect(),QColor("#15171b"));p.setRenderHint(QPainter::SmoothPixmapTransform);
    // Предпросмотр повторяет пропорции реального холста, включая прозрачные поля.
    const double ratio=zoom*std::min(double(width())/data.width,double(height())/data.height);
    const int w=std::max(1,int(std::round(data.width*ratio))),h=std::max(1,int(std::round(data.height*ratio)));
    const QRect r((width()-w)/2,(height()-h)/2,w,h);
    if(background)p.fillRect(r,background==1?QColor("#efefef"):QColor("#101010"));
    else for(int y=r.top();y<r.bottom();y+=16)for(int x=r.left();x<r.right();x+=16)
        if(((x-r.left())/16+(y-r.top())/16)%2==0)p.fillRect(QRect(x,y,std::min(16,r.right()-x+1),std::min(16,r.bottom()-y+1)),QColor("#20232a"));
    if(data.image.isNull()&&data.layers.empty()){p.setPen(QColor("#9199a5"));p.drawText(rect(),Qt::AlignCenter,T("Добавьте основное PNG","Add a base PNG"));return;}
    p.save();p.setClipRect(r);auto motion=[&](bool shake,bool breath,bool sway){
        p.translate(r.center().x()+(shake?data.frame.dx*ratio:0),r.bottom()+(shake?data.frame.dy*ratio:0));
        if(sway)p.rotate(data.frame.angle);
        if(breath)p.scale(data.frame.scale,data.frame.scale);
    };
    auto layers=[&](bool behind){
        for(const auto &l:data.layers)if(l.behind==behind&&(solo.empty()||solo==l.id)){
            p.save();motion(l.shake,l.breath,l.sway);p.translate(l.x*ratio,l.y*ratio);p.rotate(l.angle);p.scale(l.scale,l.scale);
            p.drawImage(QRectF(-w/2.,-h,w,h),l.image);p.restore();
        }
    };
    layers(true);p.save();motion(true,true,true);if(solo.empty()&&!data.image.isNull())p.drawImage(QRectF(-w/2.,-h,w,h),data.image);p.restore();layers(false);p.restore();
    if(grid){
        p.setClipRect(r);p.setPen(QColor(110,155,190,120));
        for(int i=1;i<16;++i){
            int x=r.left()+i*w/16,y=r.top()+i*h/16;
            p.drawLine(x,r.top(),x,r.bottom());p.drawLine(r.left(),y,r.right(),y);
        }
    }
}
Window::Window(Engine &e,Store s,QWidget *parent):QWidget(parent),engine(e),store(std::move(s)),hotkeys(e){
    setWindowTitle("OBS-PNG-Mizer  ·  " MIZER_VERSION);resize(1340,800);setMinimumSize(360,300);
    // Статическая палитра и небольшие отступы, без теней, эффектов и анимации UI.
    setStyleSheet(R"(QDialog,QWidget{background:#202328;color:#e5e7eb;}
        QLineEdit,QComboBox,QSpinBox,QDoubleSpinBox,QPushButton{background:#2e333b;border:1px solid #444b56;border-radius:5px;padding:3px 6px;}
        QPushButton:hover{background:#3c444f;} QPushButton:checked{background:#39594a;border-color:#6ab78b;}
        QPushButton:disabled{color:#727985;} QGroupBox{border:1px solid #393f49;border-radius:6px;margin-top:9px;padding-top:7px;}
        QGroupBox::title{subcontrol-origin:margin;left:8px;padding:0 3px;}
        QTabBar::tab{padding:6px 12px;background:#2c3036;border-top-left-radius:4px;border-top-right-radius:4px;}
        QTabBar::tab:selected{background:#414650;} QScrollArea{border:none;} QTabWidget::pane{border:1px solid #393f49;})");
    auto *root=mainLayout=new QVBoxLayout(this);root->setContentsMargins(8,8,8,8);root->setSpacing(4);
    setStyleSheet(styleSheet()+R"(
        QWidget{background:#242831;color:#e3e7ef}
        QWidget#studioRoot{background:#171b23}
        QTabBar#workspace::tab{background:#20242c;color:#bdc5d4;border-bottom:3px solid transparent;padding:10px 17px;font-weight:600}
        QTabBar#workspace::tab:hover{background:#303642}
        QTabBar#workspace::tab:selected{color:white;background:#292e39;border-bottom:3px solid #629aff}
        QPushButton,QComboBox,QLineEdit,QSpinBox,QDoubleSpinBox{background:#343a47;border:1px solid #404754;border-radius:5px;padding:5px 8px}
        QPushButton:hover{background:#414b60;border-color:#62738f}
        QPushButton:checked{background:#283e61;color:#d8e7ff;border-color:#508df8}
        QPushButton[primary="true"]{background:#396ee4;color:white;font-weight:600;border-color:#5684e3}
        QPushButton[primary="true"]:hover{background:#477ff4}
        QPushButton[item="true"]{text-align:left;padding:5px;border:1px solid transparent;background:#292e39}
        QPushButton[item="true"]:hover{background:#333d50}
        QPushButton[item="true"]:checked{background:#2c4161;border-color:#5586d6}
        QSplitter::handle{background:#141820}
        QScrollBar:vertical{background:#20242c;width:9px}
        QScrollBar::handle:vertical{background:#495364;min-height:28px;border-radius:4px}
        QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{height:0}
    )");
    setObjectName("studioRoot");
    auto *top=new QHBoxLayout;root->addLayout(top);
    auto *title=new QLabel("OBS-PNG-Mizer   /   " MIZER_VERSION);title->setStyleSheet("font-size:16px;font-weight:600;padding:6px");top->addWidget(title);
    libraryToggle=new QPushButton(T("☰  Модели","☰  Models"));libraryToggle->setCheckable(true);libraryToggle->setObjectName("libraryToggle");
    libraryToggle->setToolTip(T("Показать или скрыть библиотеку моделей.","Show or hide the model library."));top->addWidget(libraryToggle);
    modelTitle=new QLabel;modelTitle->setTextFormat(Qt::PlainText);modelTitle->setMaximumWidth(260);modelTitle->setStyleSheet("color:#adc8ff;font-weight:600");top->addWidget(modelTitle);
    editBox=new ScrollSafe<QTabBar>;editBox->setObjectName("emotionStrip");editBox->setExpanding(false);editBox->setUsesScrollButtons(true);top->addStretch();
    inactive=new QCheckBox(T("Показать неактивные","Show inactive"));top->addWidget(inactive);
    connect(inactive,&QCheckBox::toggled,this,[this]{refreshEditor();refreshEmotions();refreshLayers();});
    setAcceptDrops(true);
    undoButton=button(T("Отменить","Undo"),top,[this]{restoreEdit(false);});
    redoButton=button(T("Повторить","Redo"),top,[this]{restoreEdit(true);});
    undoButton->setToolTip(T("Отменить последнее изменение черновика (Ctrl+Z).","Undo the last draft edit (Ctrl+Z)."));redoButton->setToolTip(T("Повторить отменённое изменение.","Redo the last undone edit."));
    undoButton->setShortcut(QKeySequence::Undo);redoButton->setShortcut(QKeySequence::Redo);
    saveButton=button(T("Сохранить","Save"),top,[this]{commitDraft();});
    saveButton->setToolTip(T("Сохранить изменения модели (Ctrl+S).","Save model changes (Ctrl+S)."));saveButton->setProperty("primary",true);
    saveButton->setObjectName("saveDraft");
    auto *saveKey=new QShortcut(QKeySequence::Save,this);
    connect(saveKey,&QShortcut::activated,this,[this]{commitDraft();});
    workspace=new ScrollSafe<QTabBar>;workspace->setObjectName("workspace");root->addWidget(workspace);
    for(auto name:{T("Предпросмотр","Preview"),T("Настройки модели","Model settings"),T("Настройки плагина","Plugin settings")})workspace->addTab(name);
    workspace->setExpanding(false);
    emotionBar=new QWidget;root->addWidget(emotionBar);
    auto *emotions=new QHBoxLayout(emotionBar);emotions->setContentsMargins(2,0,2,0);
    emotions->addWidget(new QLabel(T("Состояние","State")));emotions->addWidget(editBox,1);
    addEmotionButton=button("+",emotions,[this]{addEmotion();});addEmotionButton->setToolTip(T("Создать новое состояние модели.","Create a new model state."));
    auto *manage=manageEmotions=new QPushButton(T("Управление ▾","Manage ▾"));manage->setCheckable(true);
    manage->setObjectName("manageEmotions");emotions->addWidget(manage);
    emotionPanel=new QWidget;emotionPanel->hide();root->addWidget(emotionPanel);
    auto *emotionRow=new QHBoxLayout(emotionPanel);emotionRow->setContentsMargins(0,0,0,0);
    connect(manage,&QPushButton::toggled,this,[this,manage](bool open){
        emotionPanel->setVisible(open);
        manage->setText(open?T("Управление ▴","Manage ▴"):T("Управление ▾","Manage ▾"));
    });
    emotionRow->addWidget(helpLabel(T("Эмоция","Emotion"),T("Выберите эмоцию в строке выше. Основную модель нельзя переименовать или удалить здесь. Горячие клавиши назначаются в настройках OBS.","Select an emotion above. This panel cannot rename or delete the base model. Assign hotkeys in OBS settings.")));
    emotionActions=new QWidget;emotionRow->addWidget(emotionActions);
    auto *toolsRow=new QHBoxLayout(emotionActions);toolsRow->setContentsMargins(0,0,0,0);
    button(T("Имя","Rename"),toolsRow,[this]{
        if(!sub())return;
        bool ok=false;const auto name=QInputDialog::getText(this,T("Имя эмоции","Emotion name"),T("Название","Name"),QLineEdit::Normal,qs(sub()->name),&ok).trimmed();
        if(ok&&!name.isEmpty()){sub()->name=name.left(100).toStdString();refreshEditBox();refreshLayers();markDirty();}
    });
    button(T("Дубликат","Duplicate"),toolsRow,[this]{
        if(!sub())return;
        auto copy=*sub();const auto oldId=copy.id;copy.id=QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
        copy.name+=T(" (копия)"," (copy)").toStdString();
        for(auto &layer:draft.layers)if(auto c=layer.contexts.find(oldId);c!=layer.contexts.end())layer.contexts[copy.id]=c->second;
        selectEditor(-1);draft.submodels.push_back(std::move(copy));markDirty();selectEditor(int(draft.submodels.size())-1);
    });
    clearLegacy=button(T("Сброс старого PNG","Clear legacy PNG"),toolsRow,[this]{
        if(sub()){sub()->defaultImage.clear();refreshEditor();refreshEmotions();markDirty();}
    });
    button(T("Удалить","Delete"),toolsRow,[this]{
        if(!sub()||QMessageBox::question(this,T("Удалить эмоцию","Delete emotion"),T("Удалить эмоцию %1?","Delete emotion %1?").arg(qs(sub()->name)),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
        int n=editSub;const auto id=sub()->id;selectEditor(-1);draft.submodels.erase(draft.submodels.begin()+n);
        for(auto &layer:draft.layers)layer.contexts.erase(id);
        refreshEditBox();refreshLayers();markDirty();
    });
    emotionRow->addStretch();
    voiceBar=new QWidget;root->addWidget(voiceBar);
    auto *stripRow=new QHBoxLayout(voiceBar);stripRow->setContentsMargins(0,0,0,0);
    auto *stripScroll=new QScrollArea;stripScroll->setWidgetResizable(true);stripScroll->setFixedHeight(57);
    stripScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto *stripBody=new QWidget;strip=new QHBoxLayout(stripBody);strip->setContentsMargins(0,0,0,0);
    stripScroll->setWidget(stripBody);stripRow->addWidget(new QLabel(T("Громкость","Volume")));stripRow->addWidget(stripScroll,1);
    auto *addMarker=button("+",stripRow,[this]{addLevel(int(meter->db));});addMarker->setObjectName("addMarker");addMarker->setToolTip(T("Добавить уровень громкости рядом с текущим значением.","Add a voice level near the current volume."));
    auto *expand=button(T("Шкала ▾","Scale ▾"),stripRow,[this]{meter->setVisible(meter->isHidden());meter->setProperty("expanded",!meter->isHidden());});
    connect(expand,&QPushButton::clicked,this,[this,expand]{expand->setText(meter->isHidden()?T("Шкала ▾","Scale ▾"):T("Шкала ▴","Scale ▴"));});
    expand->setObjectName("toggleScale");expand->setToolTip(T("Показать или скрыть шкалу порогов громкости.","Show or hide the volume threshold scale."));
    meter=new MeterWidget;root->addWidget(meter);meter->hide();
    panes=new QSplitter;root->addWidget(panes,1);
    auto *side=libraryPane=new QWidget;auto *libraryLayout=new QVBoxLayout(side);panes->addWidget(side);
    libraryLayout->addWidget(new QLabel(T("Библиотека моделей","Model library")));
    search=new QLineEdit;search->setPlaceholderText(T("Поиск","Search"));libraryLayout->addWidget(search);
    library=new QListWidget;library->setObjectName("modelLibrary");library->setSelectionMode(QAbstractItemView::ExtendedSelection);library->setIconSize(QSize(42,42));libraryLayout->addWidget(library,1);
    library->setToolTip(T("Ctrl — выбор отдельных моделей, Shift — диапазона.","Ctrl selects individual models; Shift selects a range."));
    library->setStyleSheet("QListWidget::item{padding:6px} QListWidget::item:selected{background:#39536b;color:white}");
    connect(search,&QLineEdit::textChanged,this,[this](const QString &filter){
        QSignalBlocker block(library);
        for(int i=0;i<library->count();++i){auto *item=library->item(i);const bool hide=!item->text().contains(filter,Qt::CaseInsensitive);if(hide)item->setSelected(false);item->setHidden(hide);}
    });
    auto panel=[this](const char *name){
        auto *area=new QScrollArea;area->setObjectName(name);area->setWidgetResizable(true);
        area->setMinimumWidth(208);panes->addWidget(area);return area;
    };
    gallery=panel("gallery");
    auto *middle=stage=new QWidget;auto *canvas=stageLayout=new QVBoxLayout(middle);panes->addWidget(middle);
    auto *tools=new QHBoxLayout;canvas->addLayout(tools);
    auto *pause=new QCheckBox(T("Пауза","Pause"));tools->addWidget(pause);
    pause->setToolTip(T("Приостановить движение в окне предпросмотра.","Pause motion in the preview window."));
    connect(pause,&QCheckBox::toggled,this,[this](bool on){engine.paused=on;});
    previewToggle=new QCheckBox(T("Предпросмотр","Preview"));previewToggle->setChecked(true);tools->addWidget(previewToggle);
    previewToggle->setToolTip(T("Проверять движение модели при редактировании.","Test model motion while editing."));
    tools->addStretch();
    button("−",tools,[this]{preview->zoom=std::max(.25,preview->zoom-.25);preview->update();})->setToolTip(T("Уменьшить масштаб предпросмотра.","Zoom out of the preview."));
    button("100%",tools,[this]{preview->zoom=1;preview->update();})->setToolTip(T("Вернуть масштаб к 100%.","Reset preview zoom to 100%."));
    button("+",tools,[this]{preview->zoom=std::min(4.,preview->zoom+.25);preview->update();})->setToolTip(T("Увеличить масштаб предпросмотра.","Zoom in on the preview."));
    preview=new PreviewWidget;canvas->addWidget(preview,1);
    preview->setFocusPolicy(Qt::StrongFocus);
    hint=new QLabel;hint->setStyleSheet("color:#aab7ca;font-size:12px");hint->setAlignment(Qt::AlignCenter);hint->setWordWrap(true);canvas->addWidget(hint);
    auto *viewTools=new QHBoxLayout;canvas->addLayout(viewTools);
    auto *bg=new ScrollSafe<QComboBox>;viewTools->addWidget(bg);
    bg->setToolTip(T("Фон предпросмотра; не меняет прозрачность источника в OBS.","Preview background; does not change OBS source transparency."));
    bg->addItems({T("Шахматка","Checker"),T("Светлый","Light"),T("Тёмный","Dark")});
    connect(bg,&QComboBox::currentIndexChanged,this,[this](int i){preview->background=i;preview->update();});
    auto *gridView=new QCheckBox(T("Сетка","Grid"));viewTools->addWidget(gridView);
    gridView->setToolTip(T("Показать сетку для выравнивания объектов.","Show a positioning grid."));
    connect(gridView,&QCheckBox::toggled,this,[this](bool on){preview->grid=on;preview->update();});
    auto *before=new QPushButton(T("До (удерживать)","Hold for before"));viewTools->addWidget(before);
    before->setToolTip(T("Удерживайте, чтобы сравнить с предыдущим видом модели. Отпустите, чтобы вернуться.","Hold to compare with the previous model view. Release to return."));
    connect(before,&QPushButton::pressed,this,[this]{preview->compare=true;preview->update();});
    connect(before,&QPushButton::released,this,[this]{preview->compare=false;preview->update();});
    button(T("Все","All"),viewTools,[this]{preview->solo.clear();preview->update();})->setObjectName("clearSolo");
    preview->drag=[this](double dx,double dy,bool finished){
        if(mode!=1||(section!=2&&section!=3)||dragLayer<0||size_t(dragLayer)>=model().layers.size())return;
        auto &l=model().layers[size_t(dragLayer)];
        if(l.locked)return;
        if(finished){
            if(!draggingPart)return;
            auto index=dragLayer;draggingPart=false;markDirty();refreshLayers();dragLayer=index;
            preview->setCursor(Qt::SizeAllCursor);return;
        }
        if(dx==0&&dy==0)return;
        if(!draggingPart)preview->previous=preview->data;
        draggingPart=true;
        auto ids=selectedObjects();if(!ids.count(l.id))ids={l.id};
        const auto state=layerState();const auto scope=layerScope();
        bool moved=false;
        for(auto &object:draft.layers){
            if(!ids.count(object.id)||object.locked)continue;
            bool ancestorSelected=false;std::string parent=object.parent;std::set<std::string> visited;
            while(!parent.empty()&&visited.insert(parent).second){
                const auto it=std::find_if(draft.layers.begin(),draft.layers.end(),[&](const auto &p){return p.id==parent;});
                if(it==draft.layers.end())break;
                if(ids.count(it->id)&&!it->locked){ancestorSelected=true;break;}
                parent=it->parent;
            }
            if(ancestorSelected)continue;
            double localX=dx,localY=dy;
            if(!object.parent.empty())for(const auto &p:preview->data.layers)if(p.id==object.parent&&p.scale>0){
                const double r=-p.angle*3.141592653589793/180;
                localX=(std::cos(r)*dx-std::sin(r)*dy)/p.scale;localY=(std::sin(r)*dx+std::cos(r)*dy)/p.scale;break;
            }
            auto pose=editingPose(object);
            const double x=std::clamp(pose.x+localX,-8192.,8192.),y=std::clamp(pose.y+localY,-8192.,8192.);
            if(x==pose.x&&y==pose.y)continue;
            pose.x=x;pose.y=y;setLayerPose(object,state,scope,pose);moved=true;
        }
        if(moved)markDirty();
    };
    status=new QLabel;status->setWordWrap(true);canvas->addWidget(status);
    simulationBar=new QWidget;canvas->addWidget(simulationBar);
    auto *simulationLayout=new QVBoxLayout(simulationBar);simulationLayout->setContentsMargins(0,0,0,0);
    auto *simulate=new ScrollSafe<QSlider>(Qt::Horizontal);simulate->setObjectName("simulation");simulate->setRange(-60,0);simulate->setValue(-60);
    simulate->setAccessibleName(T("Тест громкости","Test volume"));
    simulate->setToolTip(T("Перетащите ползунок от −60 до 0 дБ для проверки реакции модели. Цвет показывает тестовую громкость. Эфир и сохранённая модель не меняются.","Drag from −60 to 0 dB to test the model. The color shows the test volume. Live sources and saved models are unchanged."));
    auto *simulationLabel=new QLabel;simulationLabel->setObjectName("simulationLabel");simulationLabel->setWordWrap(true);
    simulationLayout->addWidget(simulationLabel);simulationLayout->addWidget(simulate);
    refreshSimulationColor(-60);
    connect(simulate,&QSlider::valueChanged,this,[this](int v){
        engine.testDb=v;refreshSimulationColor(v);
        if(mode==0&&!draft.id.empty()){
            int selected=0;
            for(int i=0;i<int(profile().levels.size());++i)if(profile().levels[size_t(i)].db<=v)selected=i;
            if(mark!=selected)mark=selected;
        }
    });
    engine.testDb=-60;
    pages=new EditorTabs;pages->tabBar()->hide();panes->addWidget(pages);
    inspector=panel("inspector");
    panes->setChildrenCollapsible(false);panes->setHandleWidth(3);
    panes->setStretchFactor(panes->indexOf(stage),1);
    panes->setStretchFactor(panes->indexOf(gallery),1);
    side->setMinimumWidth(205);
    connect(libraryToggle,&QPushButton::toggled,this,[this](bool open){
        libraryPane->setVisible(open);
        QSettings(store.root()+"/editor.ini",QSettings::IniFormat).setValue("libraryOpen",open);
    });
    QSettings prefs(store.root()+"/editor.ini",QSettings::IniFormat);
    libraryToggle->setChecked(prefs.value("libraryOpen",false).toBool());
    side->setVisible(libraryToggle->isChecked());
    auto *nav=settingsNav=new ScrollSafe<QTabBar>;nav->setObjectName("navigation");root->insertWidget(root->indexOf(voiceBar),nav);
    for(const QString &label:QStringList{T("Уровни громкости","Voice levels"),T("Эффекты и голос","Effects and voice"),T("Аксессуары","Accessories"),T("Части модели","Model parts"),T("Общее","General")})nav->addTab(label);
    connect(nav,&QTabBar::currentChanged,this,[this](int i){if(mode==1)selectSettings(i);});
    pluginNav=new ScrollSafe<QTabBar>;pluginNav->setObjectName("pluginNavigation");root->insertWidget(root->indexOf(voiceBar),pluginNav);
    pluginNav->addTab(T("Общее","General"));pluginNav->addTab(T("Ресурсы","Resources"));
    connect(pluginNav,&QTabBar::currentChanged,this,[this](int i){if(mode==2&&i>=0)pages->setCurrentIndex(i?3:4);});
    auto *settingsScroll=new QScrollArea;settingsScroll->setWidgetResizable(true);pages->addTab(settingsScroll,T("Настройки","Settings"));
    auto *settingsBody=new QWidget;auto *settings=new QVBoxLayout(settingsBody);settings->setContentsMargins(6,6,6,6);settings->setSpacing(4);settingsScroll->setWidget(settingsBody);
    auto *generalScroll=new QScrollArea;generalScroll->setWidgetResizable(true);
    auto *generalBody=new QWidget;auto *general=new QVBoxLayout(generalBody);general->setContentsMargins(6,6,6,6);general->setSpacing(4);generalScroll->setWidget(generalBody);
    auto *pluginScroll=new QScrollArea;pluginScroll->setWidgetResizable(true);
    auto *pluginBody=new QWidget;auto *pluginSettings=new QVBoxLayout(pluginBody);pluginScroll->setWidget(pluginBody);
    new Updates(store.root(),root,pluginSettings);
    auto *languageRow=new QHBoxLayout;pluginSettings->addLayout(languageRow);
    languageRow->addWidget(helpLabel("Язык / Language",T("Язык интерфейса, FAQ и подписей горячих клавиш. Применяется после перезапуска OBS.","Language of the interface, FAQ and hotkey labels. Takes effect after restarting OBS.")));
    auto *languageBox=new ScrollSafe<QComboBox>;languageRow->addWidget(languageBox);
    languageBox->addItem("Auto (OBS)", "auto");languageBox->addItem("Русский","ru");languageBox->addItem("English","en");
    languageBox->setCurrentIndex(std::max(0,languageBox->findData(store.language())));
    connect(languageBox,qOverload<int>(&QComboBox::currentIndexChanged),this,[this,languageBox](int i){
        if(i<0)return;
        if(store.saveLanguage(languageBox->itemData(i).toString()))
            QMessageBox::information(this,"Язык / Language","Перезапустите OBS, чтобы применить язык. / Restart OBS to apply the language.");
        else QMessageBox::warning(this,T("Ошибка","Error"),T("Не удалось сохранить настройки","Could not save settings"));
    });
    auto *actions=new QGridLayout;libraryLayout->addLayout(actions);
    auto addAction=[this,actions](QString label,int row,int col,std::function<void()> callback){
        auto *b=new QPushButton(label);actions->addWidget(b,row,col);connect(b,&QPushButton::clicked,this,callback);
    };
    addAction(T("+ Создать","+ New"),0,0,[this]{addModel();});addAction(T("Копия","Duplicate"),0,1,[this]{duplicateModel();});
    addAction(T("Имя","Name"),1,0,[this]{renameModel();});addAction(T("Удалить","Delete"),1,1,[this]{deleteModel();});
    addAction(T("Экспорт модели","Export model"),2,0,[this]{exportModel();});addAction(T("Импорт модели","Import model"),2,1,[this]{importModel();});
    general->addWidget(helpLabel(T("Размер источника","Source size"),T("Ширина и высота холста в пикселях для этой модели. Все PNG вписываются без растяжения и выравниваются по центру снизу. Изменение требует перезагрузки текстур.","Canvas width and height in pixels for this model. All PNGs are fitted without stretching and aligned bottom-center. Changing dimensions reloads the textures.")));
    auto *sizeForm=new QFormLayout;general->addLayout(sizeForm);
    canvasWidth=new ScrollSafe<QSpinBox>;canvasHeight=new ScrollSafe<QSpinBox>;
    for(auto *spin:{canvasWidth,canvasHeight}){spin->setRange(minCanvasSize,maxCanvasSize);spin->setSuffix(" px");spin->setKeyboardTracking(false);}
    sizeForm->addRow(T("Ширина","Width"),canvasWidth);sizeForm->addRow(T("Высота","Height"),canvasHeight);
    button(T("Размер из PNG молчания","Size from silent PNG"),general,[this]{canvasFromPng();});
    for(auto *spin:{canvasWidth,canvasHeight})connect(spin,qOverload<int>(&QSpinBox::valueChanged),this,[this](int){if(!draft.id.empty())applyCanvas();});

    general->addWidget(helpLabel(T("Варианты изображения модели","Model image variants"),T("По умолчанию PNG меняется при входе на метку и каждую секунду на ней. Сохраните модель для экспорта настроек.","By default the PNG changes on marker entry and every second while held. Save the model to export settings.")));
    modelMode=new ScrollSafe<QComboBox>;
    modelMode->addItems({T("Только по таймеру","Timer only"),T("Только при входе на метку","On marker entry only"),T("При входе на метку и по таймеру","On marker entry and timer")});
    general->addWidget(modelMode);
    modelMs=new ScrollSafe<QSpinBox>;modelMs->setRange(minVariationMs,maxVariationMs);modelMs->setSingleStep(10);
    modelMs->setSuffix(T(" мс"," ms"));modelMs->setKeyboardTracking(false);general->addWidget(modelMs);
    connect(modelMode,&QComboBox::currentIndexChanged,this,[this](int i){
        draft.variationMode=i;modelMs->setEnabled(i!=1);markDirty();
    });
    connect(modelMs,&QSpinBox::valueChanged,this,[this](int ms){draft.variationMs=ms;markDirty();});

    button(T("Открыть папку модели","Open model folder"),general,[this]{QDesktopServices::openUrl(QUrl::fromLocalFile(store.directory(model())));});
    button(T("Образы","Looks"),general,[this]{looks();});
    general->addStretch();

    connect(editBox,&QTabBar::currentChanged,this,[this](int i){if(i>=0)selectEditor(i-1);});

    markerSettings=new QWidget;settings->addWidget(markerSettings);
    auto *markerLayout=new QVBoxLayout(markerSettings);markerLayout->setContentsMargins(0,0,0,0);
    auto *thresholdRow=new QHBoxLayout;markerLayout->addLayout(thresholdRow);
    thresholdRow->addWidget(helpLabel(T("Порог выбранной метки","Selected threshold"),T("Введите точное значение от −59 до 0 дБ. Метки могут менять порядок; −60 дБ закреплена, повторяющиеся значения запрещены.","Enter an exact value from −59 to 0 dB. Markers can change order; −60 dB is fixed and duplicates are not allowed.")),1);
    thresholdBox=new ScrollSafe<QSpinBox>;thresholdBox->setRange(-60,0);thresholdBox->setSuffix(T(" дБ"," dB"));thresholdBox->setKeyboardTracking(false);thresholdRow->addWidget(thresholdBox);
    applyThreshold=button(T("Применить","Apply"),thresholdRow,[this]{
        if(!moveLevel(mark,thresholdBox->value())){
            QMessageBox::warning(this,T("Порог","Threshold"),T("Порог занят или недоступен. Выберите свободное значение от −59 до 0 дБ.","Threshold is occupied or unavailable. Choose an unused value from −59 to 0 dB."));
            refreshMarks();
        }
    });
    auto *bar=new QHBoxLayout;markerLayout->addLayout(bar);
    button(T("Удалить метку","Delete marker"),bar,[this]{removeLevel();});
    resetMarkers=button(T("Вернуть общие метки","Reset to shared markers"),markerLayout,[this]{
        if(!sub()||sub()->inheritMarkers)return;
        if(QMessageBox::question(this,T("Метки","Markers"),T("Вернуть общие метки? PNG, анимации и положения объектов на несовпадающих порогах будут убраны из состояния.","Restore shared markers? PNG, animation and placement overrides at unmatched thresholds will be removed from this state."))!=QMessageBox::Yes)return;
        for(auto &layer:model().layers)for(const auto &l:sub()->levels)if(std::none_of(model().levels.begin(),model().levels.end(),[&](const auto &base){return base.db==l.db;}))eraseLayerContextMarker(layer,sub()->id,l.db);
        sub()->inheritMarkers=true;syncMarkers(model(),*sub());mark=0;refreshMarks();refreshEditor();markDirty();
    });
    auto *body=new QWidget;editorLayout=new QVBoxLayout(body);editorLayout->setContentsMargins(0,0,0,0);settings->addWidget(body);settings->addStretch();
    pages->addTab(generalScroll,T("Модель","Model"));
    auto *layerScroll=new QScrollArea;layerScroll->setWidgetResizable(true);pages->addTab(layerScroll,T("Аксессуары и части","Accessories and parts"));
    auto *layerBody=new QWidget;layerLayout=new QVBoxLayout(layerBody);layerScroll->setWidget(layerBody);
    layerLayout->addWidget(helpLabel(T("Общие слои модели","Shared model layers"),T("Части и аксессуары общие для всех состояний. Видимость можно ограничить эмоцией или уровнем громкости. Сохраните изменения модели; для временной проверки используйте Предпросмотр.","Parts and accessories are shared across states. Visibility can depend on expression or voice level. Save model changes; use Preview for temporary tests.")));
    auto *folds=new QHBoxLayout;layerLayout->addLayout(folds);
    auto fold=[this](bool open){
        if(!layerPanel)return;
        for(auto *b:layerPanel->findChildren<QPushButton*>("foldToggle"))b->setChecked(open);
    };
    button(T("Свернуть все","Collapse all"),folds,[fold]{fold(false);});
    button(T("Развернуть все","Expand all"),folds,[fold]{fold(true);});
    auto *layerActions=new QHBoxLayout;layerLayout->addLayout(layerActions);
    button(T("+ Изображение","+ Image"),layerActions,[this]{addLayer(false);});
    objectList=new QListWidget;objectList->setObjectName("objectList");
    objectList->setSelectionMode(QAbstractItemView::ExtendedSelection);
    objectList->setIconSize(QSize(26,26));objectList->setMinimumHeight(78);objectList->setMaximumHeight(126);
    layerLayout->addWidget(objectList);
    connect(objectList,&QListWidget::itemSelectionChanged,this,[this]{QTimer::singleShot(0,this,[this]{if(mode==1&&(section==2||section==3)){revealLayer.clear();refreshLayers(false);}});});
    auto *objectActions=new QHBoxLayout;layerLayout->addLayout(objectActions);
    button(T("Выше","Up"),objectActions,[this]{moveSelectedObjects(-1);});
    button(T("Ниже","Down"),objectActions,[this]{moveSelectedObjects(1);});
    button(T("Удалить выбранные","Delete selected"),objectActions,[this]{deleteSelectedObjects();});
    auto *faq=new QTextBrowser;faq->setOpenExternalLinks(true);faq->setHtml(QString::fromUtf8(englishUi?faqHtmlEn:faqHtml));pluginSettings->addWidget(new QLabel("FAQ"));faq->setMinimumHeight(300);pluginSettings->addWidget(faq,1);
    auto *stats=new QLabel;stats->setWordWrap(true);stats->setMargin(14);
    pages->addTab(stats,T("Ресурсы","Resources"));
    pages->addTab(pluginScroll,T("Настройки плагина","Plugin settings"));
    auto *poll=new QTimer(stats);poll->setInterval(1000);
    connect(poll,&QTimer::timeout,stats,[this,stats]{
        if(!isVisible()||!engine.monitoring.load())return;
        const auto p=engine.preview();
        double mb=engine.textureBytes.load()/1e6;
        auto report=T("Предпросмотр модели\nТекстур: %1\nВидимых слоёв: %2\nVRAM (оценка RGBA): %3 MB\nRAM (миниатюры): %6 MB\nCPU, шаг анимации: %4 мс\nЗагрузка: %5 мс",
            "Editor preview\nTextures: %1\nVisible layers: %2\nVRAM (estimated RGBA): %3 MB\nRAM (thumbnails): %6 MB\nCPU, animation step: %4 ms\nLoad: %5 ms")
            .arg(qulonglong(p.textures)).arg(qulonglong(p.layers.size())).arg(mb,0,'f',2)
            .arg(engine.stepUs.load()/1000.,0,'f',3).arg(engine.loadMs.load()).arg(engine.previewBytes.load()/1e6,0,'f',2);
        for(auto &t:outputs.snapshot()){
            t.player->monitoring=true;
            const auto gpu=t.player->gpuNs.load();
            report+=QString("\n\n%1 · CPU %2 ms · GPU %3 ms").arg(t.name)
                .arg(t.player->renderUs.load()/1000.,0,'f',3)
                .arg(gpu?QString::number(gpu/1e6,'f',3):QString("n/a"));
        }
        stats->setTextFormat(Qt::PlainText);stats->setText(report);
    });
    connect(pages,&QTabWidget::currentChanged,stats,[poll](int page){if(page==3)poll->start();else poll->stop();});
    connect(previewToggle,&QCheckBox::toggled,this,[this](bool on){preview->setVisible(on);updateActivity();});
    connect(pages,&QTabWidget::currentChanged,this,[this](int page){updateActivity();});
    meter->selectMark=[this](int n){allLayerMarks=false;mark=n;refreshMarks();refreshEditor();};
    meter->addMark=[this](int n){addLevel(n);};meter->moveMark=[this](int n,int d){if(!moveLevel(n,d))refreshMarks();};
    connect(library,&QListWidget::currentRowChanged,this,[this](int i){
        if(i<0||i==index||QApplication::keyboardModifiers().testFlag(Qt::ControlModifier)||QApplication::keyboardModifiers().testFlag(Qt::ShiftModifier))return;
        QTimer::singleShot(0,this,[this,i]{if(i==index||library->currentRow()!=i)return;const auto selected=library->selectedItems();
            if(selected.size()==1&&!selected.front()->isHidden()&&library->row(selected.front())==i)activate(i);});
    });
    connect(library,&QListWidget::itemClicked,this,[this](QListWidgetItem *item){
        if(!item||QApplication::keyboardModifiers().testFlag(Qt::ControlModifier)||QApplication::keyboardModifiers().testFlag(Qt::ShiftModifier))return;
        const int row=library->row(item);
        QTimer::singleShot(0,this,[this,row]{if(row!=index&&row==library->currentRow()&&library->selectedItems().size()==1)activate(row);});
    });

    models=store.loadAll();
    if(models.empty()){models.push_back(store.create(T("Новая модель","New model")));store.save(models.front());}
    const auto active=store.active();
    for(size_t i=0;i<models.size();++i)if(models[i].id==active)index=int(i);
    refreshModels();activate(index);
    connect(workspace,&QTabBar::currentChanged,this,[this](int i){changeMode(i);});
    changeMode(0);
    uiTimer.setInterval(33);connect(&uiTimer,&QTimer::timeout,this,[this]{updatePreview();});
    reconnectTimer.setInterval(250);
    connect(&reconnectTimer,&QTimer::timeout,this,[this]{refreshOutputs();});reconnectTimer.start();
}
Window::~Window(){for(auto &t:outputs.snapshot())t.player->monitoring=false;QSettings(store.root()+"/editor.ini",QSettings::IniFormat).setValue("layout23/"+QString::number(mode),panes->saveState());uiTimer.stop();reconnectTimer.stop();engine.previewOpen=false;engine.releasePreviewTextures();}
void Window::showEvent(QShowEvent*e){QWidget::showEvent(e);refreshStudio();updateActivity();}
void Window::hideEvent(QHideEvent*e){engine.monitoring=false;for(auto &t:outputs.snapshot())t.player->monitoring=false;QWidget::hideEvent(e);uiTimer.stop();engine.previewOpen=false;engine.releasePreviewTextures();engine.reconnectAudio();}
void Window::closeEvent(QCloseEvent *e){
    if(resolveDirty())QWidget::closeEvent(e);else e->ignore();
}
void Window::updateActivity(){
    engine.monitoring=isVisible()&&mode==2&&pages->currentIndex()==3;
    for(auto &t:outputs.snapshot())t.player->monitoring=engine.monitoring.load();
    const bool full=isVisible()&&((mode!=2&&previewToggle->isChecked())||engine.monitoring.load());

    engine.previewOpen=full;
    if(full){uiTimer.setInterval(previewToggle->isChecked()?33:50);uiTimer.start();updatePreview();}else {uiTimer.stop();engine.releasePreviewTextures();}
    engine.reconnectAudio();
}
void Window::refreshModels(){
    QSignalBlocker block(library);library->clear();
    std::vector<std::pair<std::string,std::string>> names;
    for(auto &m:models){
        auto &shown=m.id==draft.id?draft:m;
        names.emplace_back(m.id,m.name);
        auto *item=new QListWidgetItem(qs(shown.name),library);
        if(!shown.levels.front().image.empty())item->setIcon(QIcon(store.imagePath(shown,shown.levels.front().image)));
        item->setHidden(!item->text().contains(search->text(),Qt::CaseInsensitive));
    }
    modelTitle->setText(qs(draft.id.empty()?savedModel().name:draft.name));modelTitle->setToolTip(modelTitle->text());
    library->setCurrentRow(index);
    if(library->currentItem()&&library->currentItem()->isHidden())library->currentItem()->setSelected(false);
    std::lock_guard guard(outputs.lock);
    outputs.library=std::move(names);
    outputs.legacyModel=savedModel().id;outputs.legacyAudio=savedModel().audioUuid;
}
void Window::refreshOutputs(){
    for(auto &t:outputs.snapshot(false,true)){
        auto it=std::find_if(models.begin(),models.end(),[&](auto &m){return m.id==t.model;});
        Model copy=it==models.end()?Model{}:(it->id==draft.id?draft:*it);
        copy.audioUuid=t.audio;
        t.player->setModel(copy,store.directory(copy)+"/Images");
    }
    auto all=outputs.snapshot();
    for(auto &t:all){
        t.player->reconnectAudio();
        t.player->configureMusic(t.music);
#ifndef MIZER_CAPTURE
        if(auto *src=obs_get_source_by_uuid(t.uuid.c_str())){
            t.name=QString::fromUtf8(obs_source_get_name(src));obs_source_release(src);
        }
#endif
    }
    if(!quickDock||!target)return;
    QStringList ids;
    for(auto &t:all)ids<<qs(t.uuid)+"/"+qs(t.model)+"/"+t.name;
    if(target->property("outputs").toStringList()==ids)return;
    target->setProperty("outputs",ids);
    auto old=target->currentData();QSignalBlocker guard(target);target->clear();
    target->addItem(T("Все источники","All sources"),QString());
    for(auto &t:all)target->addItem(t.name,qs(t.uuid));
    target->setCurrentIndex(std::max(0,target->findData(old)));updateTarget();
}
void Window::updateTarget(){
    {std::lock_guard guard(outputs.lock);outputs.selected=target->currentData().toString().toStdString();}
    refreshEmotionDock();
}
Engine &Window::dockPlayer(){
    // The dock reads a snapshot of the selected player on the GUI thread.
    auto selected=outputs.snapshot(true);
    dockOwner=selected.empty()?nullptr:selected.front().player;
    return dockOwner?*dockOwner:engine;
}
const Model &Window::dockModel(){
    auto selected=outputs.snapshot(true);
    if(!selected.empty())
        for(auto &m:models)if(m.id==selected.front().model)return m.id==draft.id?draft:m;
    return draft;
}

void Window::refreshCanvas(){
    QSignalBlocker w(canvasWidth),h(canvasHeight);
    canvasWidth->setValue(model().width);canvasHeight->setValue(model().height);
}
void Window::canvasFromPng(){
    const auto &file=model().levels.front().image;
    QImageReader reader(store.imagePath(model(),file),"png");
    auto size=reader.size();
    if(file.empty()||!size.isValid()){QMessageBox::warning(this,"PNG",T("Сначала загрузите основное PNG для молчания.","First add the base PNG for the silent state."));return;}
    if(size.width()>maxCanvasSize||size.height()>maxCanvasSize)
        size=size.scaled(maxCanvasSize,maxCanvasSize,Qt::KeepAspectRatio);
    {QSignalBlocker w(canvasWidth),h(canvasHeight);canvasWidth->setValue(size.width());canvasHeight->setValue(size.height());}applyCanvas();
}
void Window::applyCanvas(){
    const int w=canvasWidth->value(),h=canvasHeight->value();
    if(model().width==w&&model().height==h)return;
    std::set<std::string> images;
    for(const auto &level:model().levels){
        if(!level.image.empty())images.insert(level.image);
        for(const auto &idle:level.idle)if(!idle.image.empty())images.insert(idle.image);
    }
    for(const auto &file:imageFiles(model()))images.insert(file);
    const double estimate=double(w)*h*4*images.size()/1048576.;
    if(estimate>1024 && QMessageBox::question(this,T("Размер источника","Source size"),
        QString(T("Оценка памяти текстур: %1 MiB. Во время загрузки требуется дополнительная оперативная и видеопамять. Продолжить?","Estimated texture memory: %1 MiB. Loading requires additional RAM and VRAM. Continue?")).arg(estimate,0,'f',0))!=QMessageBox::Yes){
        refreshCanvas();return;
    }
    model().width=w;model().height=h;markDirty();
}
void Window::refreshSimulationColor(int db){
    if(auto *slider=findChild<QSlider*>("simulation")){
        const auto color=levelColor(db);
        // Keep the handle visible even at minimum; avoid relaying out an unchanged style.
        if(slider->property("volumeColor").toString()!=color){
            slider->setProperty("volumeColor",color);
            slider->setStyleSheet(QString("QSlider::groove:horizontal{height:5px;background:#383c43;border-radius:2px;}"
                "QSlider::sub-page:horizontal{background:%1;border-radius:2px;}"
                "QSlider::handle:horizontal{background:%1;border:1px solid #e5e7eb;width:15px;margin:-4px 0;border-radius:4px;}"
                "QSlider::handle:horizontal:focus{border:2px solid white;}").arg(color));
        }
    }
    if(auto *label=findChild<QLabel*>("simulationLabel"))
        label->setText(T("Тест громкости · только предпросмотр","Test volume · preview only")+" · "+QString::number(db)+T(" дБ"," dB"));
}
void Window::refreshMarks(){
    revealLayer.clear();
    while(auto *item=strip->takeAt(0)){if(auto *w=item->widget()){w->hide();w->deleteLater();}delete item;}
    const bool layerMode=mode==1&&(section==2||section==3);
    if(layerMode){
        auto *all=button(T("Все метки","All levels"),strip,[this]{allLayerMarks=true;refreshMarks();});
        all->setObjectName("allLayerMarks");all->setCheckable(true);all->setChecked(allLayerMarks);
        all->setToolTip(T("Массовое редактирование; холст показывает молчание. Сам выбор ничего не изменяет.","Bulk editing; canvas shows silence. Selecting this does not change data."));
    }
    for(int n=0;n<int(profile().levels.size());++n){
        const auto &l=profile().levels[size_t(n)];
        QString name=qs(l.label);
        if(name.isEmpty()&&sub()&&sub()->inheritMarkers&&size_t(n)<model().levels.size())name=qs(model().levels[size_t(n)].label);
        auto *b=button(name.isEmpty()?QString::number(l.db)+T(" дБ"," dB"):name,strip,[this,n]{meter->selectMark(n);});
        const auto color=levelColor(l.db);
        b->setObjectName("voiceLevel");b->setProperty("volumeDb",l.db);b->setProperty("volumeColor",color);
        b->setMinimumHeight(30);
        b->setToolTip(b->text()+" · "+QString::number(l.db)+T(" дБ\nПорог уровня. Цвет соответствует этому значению на шкале от −60 до 0 дБ."," dB\nLevel threshold. The color matches this value on the −60 to 0 dB scale."));
        b->setStyleSheet(QString("QPushButton{border:1px solid #444b56;border-bottom:3px solid %1;}"
            "QPushButton:hover{border-color:#b1bfce;border-bottom-color:%1;}"
            "QPushButton:checked{background:#354a66;border:1px solid #8bb6ff;border-bottom:3px solid %1;font-weight:600;}"
            "QPushButton:focus{border:1px solid white;border-bottom:3px solid %1;}").arg(color));
        b->setCheckable(true);b->setChecked(n==mark&&!(layerMode&&allLayerMarks));
    }
    strip->addStretch();
    engine.testDb=layerMode&&allLayerMarks?-60:level().db;
    localPose=false;
    if(auto *slider=findChild<QSlider*>("simulation"))slider->setValue(engine.testDb.load());
    refreshSimulationColor(engine.testDb.load());
    const int db=level().db;
    int count=0;
    for(auto &l:model().layers)if(!l.allows(db))++count;
    for(auto &e:model().submodels)if(std::none_of(e.levels.begin(),e.levels.end(),[db](auto &l){return l.db==db;}))++count;
    const auto effective=sub()?resolveProfile(model(),sub()->id).levels[size_t(mark)]:level();
    for(const auto &idle:effective.idle)if(!idle.enabled)++count;
    inactive->setText(T("Показать неактивные","Show inactive")+QString(" (%1)").arg(count));
    refreshEmotions();
    if(mode==1&&(section==2||section==3))refreshLayers();
    refreshStudio();
    meter->marks.clear();for(auto &l:profile().levels)meter->marks.push_back(l.db);
    meter->selected=mark;meter->editable=true;meter->inherited=sub()&&sub()->inheritMarkers;meter->update();
    inheritedStyle(thresholdBox,sub()&&sub()->inheritMarkers);
    resetMarkers->setVisible(sub()&&!sub()->inheritMarkers);
    const bool editable=mark>0&&meter->editable;
    thresholdBox->setEnabled(editable);applyThreshold->setEnabled(editable);
    thresholdBox->setRange(editable?-59:-60,0);thresholdBox->setValue(level().db);
}
void Window::restoreEdit(bool redo){
    if(auto *focus=QApplication::focusWidget();focus&&isAncestorOf(focus))focus->clearFocus();
    auto &source=redo?future:past;if(source.empty())return;
    const bool refreshRuntime=!store.equivalent(draft,source.back(),true);
    (redo?past:future).push_back(draft);
    draft=std::move(source.back());source.pop_back();checkpoint=draft;
    editSub=std::min(editSub,int(draft.submodels.size())-1);
    mark=std::min(mark,int(profile().levels.size())-1);
    QSignalBlocker a(modelMode),b(modelMs);
    modelMode->setCurrentIndex(draft.variationMode);modelMs->setValue(draft.variationMs);
    modelMs->setEnabled(draft.variationMode!=1);
    refreshCanvas();refreshEditBox();refreshMarks();refreshEditor();refreshLayers();refreshEmotions();markDirty(refreshRuntime);
    if(refreshRuntime){engine.clearEmotion();if(sub())engine.triggerEmotion(draft.id,sub()->id);}refreshStudio();
}
void Window::dragEnterEvent(QDragEnterEvent *e){
    if(mode!=1||(section!=2&&section!=3))return;
    for(auto &url:e->mimeData()->urls())if(url.isLocalFile()&&url.toLocalFile().endsWith(".png",Qt::CaseInsensitive)){e->acceptProposedAction();return;}
}
void Window::dropEvent(QDropEvent *e){
    if(mode!=1||(section!=2&&section!=3))return;
    bool added=false;
    for(auto &url:e->mimeData()->urls()){
        auto path=url.toLocalFile();if(!path.endsWith(".png",Qt::CaseInsensitive))continue;
        Layer l;l.image=store.importPng(draft,path);if(l.image.empty())continue;
        l.id=QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
        l.name=QFileInfo(path).completeBaseName().left(100).toStdString();l.part=l.enabled=section==3;
        draft.layers.push_back(std::move(l));added=true;
    }
    if(added){refreshLayers();markDirty();e->acceptProposedAction();}
}
void Window::looks(){
    if(draft.id.empty())return;
    if(!previewToggle->isChecked())previewToggle->setChecked(true);
    if(engine.preview().loading){
        QMessageBox::information(this,"PNG-Mizer",T("Модель ещё загружается. Повторите после загрузки.","Model is loading. Try again once it is ready."));return;
    }
    QDialog dialog(this);dialog.setWindowTitle(T("Образы","Looks"));dialog.resize(820,540);
    auto *layout=new QHBoxLayout(&dialog);auto *controls=new QVBoxLayout;layout->addLayout(controls,2);
    auto *view=new PreviewWidget;layout->addWidget(view,3);
    view->background=preview->background;view->grid=preview->grid;
    auto *saved=new QComboBox;controls->addWidget(saved);
    auto presets=draft.looks;
    for(auto &p:presets)saved->addItem(qs(p.first));
    saved->setCurrentIndex(-1);saved->setPlaceholderText(T("Выбрать образ","Select a look"));
    auto *area=new QScrollArea;area->setWidgetResizable(true);controls->addWidget(area);
    auto *body=new QWidget;area->setWidget(body);auto *form=new QFormLayout(body);
    form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    std::map<std::string,QComboBox*> groups;
    std::map<std::string,QCheckBox*> checks;
    std::set<std::string> exclusive;
    for(auto &l:draft.layers)if(!l.group.empty()&&l.exclusive)exclusive.insert(l.group);
    for(auto &l:draft.layers)if(l.trigger==LayerTrigger::Manual){
        if(exclusive.count(l.group)){
            auto &box=groups[l.group];
            if(!box){box=new ScrollSafe<QComboBox>;form->addRow(qs(l.group),box);}
            box->addItem(qs(l.name),qs(l.id));
        }else{
            auto *box=new QCheckBox(qs(l.name));checks[l.id]=box;form->addRow(qs(l.group),box);
        }
    }
    auto restore=[&](const std::set<std::string> &ids){
        for(auto &p:groups){
            auto *box=p.second;QSignalBlocker block(box);box->setCurrentIndex(0);
            for(int i=0;i<box->count();++i)if(ids.count(box->itemData(i).toString().toStdString()))box->setCurrentIndex(i);
        }
        for(auto &p:checks){QSignalBlocker block(p.second);p.second->setChecked(ids.count(p.first)!=0);}
    };
    auto selected=[&]{
        std::set<std::string> ids;
        for(auto &p:groups)ids.insert(p.second->currentData().toString().toStdString());
        for(auto &p:checks)if(p.second->isChecked())ids.insert(p.first);
        return ids;
    };
    auto initial=engine.outfit();
    restore(initial);view->data=engine.preview();
    auto apply=[&]{view->previous=view->data;engine.wear(draft.id,selected());};
    for(auto &p:groups)connect(p.second,&QComboBox::currentIndexChanged,&dialog,apply);
    for(auto &p:checks)connect(p.second,&QCheckBox::toggled,&dialog,apply);
    connect(saved,&QComboBox::activated,&dialog,[&]{restore(presets.at(saved->currentText().toStdString()));apply();});
    if(!groups.empty()){
        auto *combinations=button(T("Сочетания…","Combinations…"),controls,[&]{
            if(auto ids=chooseCombination(&dialog,selected())){restore(*ids);apply();}
        });
        combinations->setObjectName("lookCombinations");
        combinations->setToolTip(T("Выбрать сочетание вариантов в редакторе образов.","Choose a combination of variants in the look editor."));
    }
    auto *step=new QHBoxLayout;controls->addLayout(step);
    auto advance=[&](int delta){
        for(auto &p:groups){
            auto *box=p.second;int next=box->currentIndex()+delta;
            QSignalBlocker block(box);box->setCurrentIndex((next+box->count())%box->count());
            if(next>=0&&next<box->count()){apply();return;}
        }
        for(auto &p:checks){
            QSignalBlocker block(p.second);p.second->toggle();
            if(p.second->isChecked()==(delta>0))break;
        }
        apply();
    };
    button(T("Назад","Previous"),step,[&]{advance(-1);});
    button(T("Далее","Next"),step,[&]{advance(1);});
    auto *before=new QPushButton(T("До","Before"));step->addWidget(before);
    connect(before,&QPushButton::pressed,&dialog,[&]{view->compare=true;view->update();});
    connect(before,&QPushButton::released,&dialog,[&]{view->compare=false;view->update();});
    button(T("Запомнить образ…","Save look…"),controls,[&]{
        auto name=QInputDialog::getText(&dialog,T("Образ","Look"),T("Название","Name")).trimmed();
        if(name.isEmpty())return;
        if(saved->findText(name)<0)saved->addItem(name);
        else if(QMessageBox::question(&dialog,"PNG-Mizer",T("Заменить образ?","Replace look?"))!=QMessageBox::Yes)return;
        presets[name.toStdString()]=selected();saved->setCurrentText(name);
    });
    button(T("Удалить образ","Delete look"),controls,[&]{
        if(saved->currentIndex()<0)return;
        presets.erase(saved->currentText().toStdString());saved->removeItem(saved->currentIndex());saved->setCurrentIndex(-1);
    });
    auto *applyInfo=new QLabel(T("Применить изменит образы и начальную видимость слоёв в черновике модели.",
        "Apply updates looks and initial layer visibility in the model draft."));applyInfo->setWordWrap(true);controls->addWidget(applyInfo);
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);controls->addWidget(buttons);
    buttons->button(QDialogButtonBox::Ok)->setText(T("Применить","Apply"));
    connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    QTimer timer;connect(&timer,&QTimer::timeout,&dialog,[&]{view->data=engine.preview();view->update();});timer.start(40);
    const bool accepted=dialog.exec()==QDialog::Accepted;timer.stop();
    if(!accepted){engine.wear(draft.id,initial);return;}
    auto ids=selected();draft.looks=std::move(presets);
    for(auto &l:draft.layers)if(l.trigger==LayerTrigger::Manual)l.enabled=ids.count(l.id)!=0;
    markDirty();refreshLayers();engine.wear(draft.id,ids);
    for(auto &t:outputs.snapshot())if(t.model==draft.id)t.player->wear(draft.id,ids);
}
void Window::batchLayers(){
    QDialog dialog(this);dialog.setWindowTitle(T("Групповая правка","Batch edit"));
    auto *layout=new QVBoxLayout(&dialog);auto *list=new QListWidget;layout->addWidget(list);
    for(size_t n=0;n<draft.layers.size();++n){
        auto &l=draft.layers[n];if(l.part!=(section==3))continue;
        auto *item=new QListWidgetItem(qs(l.name),list);item->setData(Qt::UserRole,int(n));item->setCheckState(Qt::Unchecked);
    }
    auto *x=number(0,-8192,8192,1,1," px"),*y=number(0,-8192,8192,1,1," px");
    x->setPrefix("Δ X ");y->setPrefix("Δ Y ");layout->addWidget(x);layout->addWidget(y);
    auto *motion=new QComboBox;motion->addItems({T("Не менять дрожание","Keep shake settings"),T("Включить дрожание","Enable shake"),T("Выключить дрожание","Disable shake")});layout->addWidget(motion);
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);layout->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    if(dialog.exec()!=QDialog::Accepted)return;
    for(int n=0;n<list->count();++n)if(list->item(n)->checkState()==Qt::Checked){
        auto &l=draft.layers[size_t(list->item(n)->data(Qt::UserRole).toInt())];
        if(l.locked)continue;
        l.x=std::clamp(l.x+x->value(),-8192.,8192.);l.y=std::clamp(l.y+y->value(),-8192.,8192.);
        if(motion->currentIndex())l.followShake=motion->currentIndex()==1;
    }
    refreshLayers();markDirty();
}
void Window::markDirty(bool refreshRuntime){
    if(draft.id.empty())return;
    if(editSub<0)for(auto &s:model().submodels)syncMarkers(model(),s);
    if(!draggingPart&&!store.equivalent(checkpoint,draft)){
        if(refreshRuntime&&dragLayer<0)preview->previous=preview->data;
        if(past.size()>=20)past.erase(past.begin());
        past.push_back(std::move(checkpoint));checkpoint=draft;future.clear();
    }
    undoButton->setEnabled(!past.empty());redoButton->setEnabled(!future.empty());
    // Quick access is editor metadata only; do not rebind players or reset active events.
    if(refreshRuntime){
        const auto dir=store.directory(draft)+"/Images";
        auto test=draft;test.audioUuid.clear();
        engine.setModel(std::move(test),dir);
        for(auto &t:outputs.snapshot())if(t.model==draft.id){
            auto live=draft;live.audioUuid=t.audio;t.player->setModel(std::move(live),dir);
        }
    }
    dirty=!store.equivalent(draft,savedModel());
    if(quickDock&&dockModel().id==draft.id&&!draggingPart)refreshEmotionDock();
    saveButton->setEnabled(true);saveButton->setVisible(mode==1||dirty);saveButton->setText(dirty?T("Сохранить *","Save *"):T("Сохранить","Save"));
}
bool Window::commitDraft(){
    if(auto *focus=QApplication::focusWidget();focus&&isAncestorOf(focus)&&focus!=saveButton)focus->clearFocus();
    Model candidate=draft;
    QStringList missing;
    for(const auto &file:imageFiles(candidate))if(!QFileInfo(store.imagePath(candidate,file)).isFile())missing<<qs(file);
    if(!missing.isEmpty()){
        QMessageBox dialog(QMessageBox::Warning,T("Нет изображений","Missing images"),
            T("Недоступно PNG: %1. При сохранении будут удалены связанные кадры или элементы. Отмените сохранение, чтобы восстановить файлы вручную.",
              "Missing PNGs: %1. Saving removes affected frames or elements. Cancel to restore files manually.").arg(missing.size()),QMessageBox::Cancel,this);
        QStringList details;
        auto inspect=[&](QString label,const auto &media){
            if(media.animation.empty()&&missing.contains(qs(media.image)))details<<label+" · "+qs(media.image);
            int i=0;
            for(const auto &f:media.animation){
                const auto frame=label+T(" · кадр "," · frame ")+QString::number(++i);
                if(missing.contains(qs(f.image)))details<<frame+" · "+qs(f.image);
                for(const auto &o:f.objects)if(missing.contains(qs(o.image)))details<<frame+" · "+qs(o.image);
            }
        };
        auto inspectLevels=[&](const auto &profile){
            for(const auto &l:profile.levels){
                auto label=qs(profile.name)+" · "+QString::number(l.db)+" dB";inspect(label,l);
                for(const auto &e:l.idle)inspect(label+" · "+qs(e.name),e);
                for(const auto &v:l.variations)if(missing.contains(qs(v)))details<<label+" · "+qs(v);
            }
        };
        inspectLevels(candidate);for(const auto &s:candidate.submodels){
            inspectLevels(s);if(missing.contains(qs(s.defaultImage)))details<<qs(s.name)+" · "+qs(s.defaultImage);
        }
        for(const auto &l:candidate.layers){
            inspect(qs(l.name),l);for(const auto &e:l.events)inspect(qs(l.name)+T(" · анимация"," · animation"),e);
        }
        dialog.setDetailedText(details.join("\n"));dialog.setDefaultButton(QMessageBox::Cancel);
        auto *proceed=dialog.addButton(T("Сохранить без них","Save without them"),QMessageBox::AcceptRole);
        dialog.exec();if(dialog.clickedButton()!=proceed)return false;
        rewriteAssets(candidate,[&](std::string &s){return !missing.contains(qs(s));});
    }
    const bool refreshRuntime=!store.equivalent(candidate,savedModel(),true);
    if(!store.save(candidate)){
        QMessageBox::warning(this,T("Ошибка","Error"),T("Не удалось сохранить модель. Черновик оставлен без изменений.","Could not save model. Draft retained."));return false;
    }
    if(!missing.isEmpty()){
        draft=std::move(candidate);refreshEditor();refreshLayers();refreshMarks();
    }
    models[size_t(index)]=draft;dirty=false;markDirty(refreshRuntime);refreshModels();refreshStudio();

    hotkeys.sync(models);refreshEmotionDock();refreshEmotions();
    return true;
}
bool Window::resolveDirty(){
    if(auto *focus=QApplication::focusWidget();focus&&isAncestorOf(focus))focus->clearFocus();
    if(!dirty)return true;
    const auto choice=QMessageBox::question(this,T("Несохранённые изменения","Unsaved changes"),
        T("Без сохранения изменения будут потеряны. Сохранить?","Unsaved changes will be lost. Save changes?"),QMessageBox::Save|QMessageBox::Discard|QMessageBox::Cancel,QMessageBox::Save);
    if(choice==QMessageBox::Save)return commitDraft();
    if(choice==QMessageBox::Discard){loadDraft();engine.clearEmotion();refreshEmotionDock();return true;}
    return false;
}
void Window::loadDraft(){
    artwork.clear();localPose=false;allLayerMarks=false;revealLayer.clear();preview->solo.clear();preview->previous={};draggingPart=false;past.clear();future.clear();dragLayer=-1;draft=savedModel();checkpoint=draft;editSub=-1;mark=0;dirty=false;
    {QSignalBlocker a(modelMode),b(modelMs);
        modelMode->setCurrentIndex(draft.variationMode);
        modelMs->setEnabled(draft.variationMode!=1);modelMs->setValue(draft.variationMs);}
    for(auto &s:draft.submodels)syncMarkers(draft,s);
    refreshModels();refreshCanvas();refreshEditBox();refreshMarks();refreshEditor();refreshEmotions();refreshLayers();markDirty();
}
void Window::activate(int i){
    if(i<0||i>=int(models.size()))return;
    if(!draft.id.empty()&&!resolveDirty()){refreshModels();return;}
    index=i;loadDraft();
    engine.clearEmotion();refreshStudio();
    if(!store.saveActive(savedModel().id))blog(LOG_WARNING,"[OBS-PNG-Mizer] Active model save failed");
    hotkeys.sync(models);refreshEmotionDock();
}
void Window::refreshEditBox(){
    QSignalBlocker guard(editBox);while(editBox->count())editBox->removeTab(0);editBox->addTab(T("★ Основная модель","★ Base model"));
    editBox->setTabTextColor(0,QColor("#adc8ff"));
    for(const auto &s:model().submodels)editBox->addTab(qs(s.name));
    editBox->setCurrentIndex(editSub+1);refreshEmotions();
}
void Window::selectEditor(int i){
    if(i>=int(model().submodels.size())||i< -1)return;
    revealLayer.clear();
    const int db=mode==0?engine.testDb.load():level().db;editSub=i;mark=0;
    if(auto *s=sub())syncMarkers(model(),*s);
    for(size_t n=0;n<profile().levels.size();++n)if(mode==0?profile().levels[n].db<=db:profile().levels[n].db==db)mark=int(n);
    engine.clearEmotion();if(sub())engine.triggerEmotion(model().id,sub()->id);
    refreshEditBox();refreshMarks();refreshEditor();
    if(mode==0){engine.testDb=db;if(auto *slider=findChild<QSlider*>("simulation"))slider->setValue(db);}
}
void Window::exportModel(){
    if(!resolveDirty())return;
    auto path=QFileDialog::getSaveFileName(this,T("Экспорт модели","Export model"),qs(model().name)+".pngmizer","PNG-Mizer (*.pngmizer)");
    if(path.isEmpty())return;if(!path.endsWith(".pngmizer",Qt::CaseInsensitive))path+=".pngmizer";
    if(!store.exportModel(model(),path))QMessageBox::warning(this,T("Экспорт","Export"),T("Не удалось сохранить пакет. Проверьте PNG и свободное место.","Could not save package. Check PNG files and disk space."));
}
void Window::importModel(){
    if(!resolveDirty())return;
    const auto path=QFileDialog::getOpenFileName(this,T("Импорт модели","Import model"),{},"PNG-Mizer (*.pngmizer)");if(path.isEmpty())return;
    Model imported;
    if(!store.importModel(path,imported)){QMessageBox::warning(this,T("Импорт","Import"),T("Пакет повреждён или не поддерживается.","Package is invalid or unsupported."));return;}
    models.push_back(std::move(imported));activate(int(models.size())-1);
    QMessageBox::information(this,T("Импорт","Import"),T("Модель импортирована. Использован аудиоисточник по умолчанию; при необходимости измените его во вкладке Модель. Горячие клавиши назначаются в OBS.","Model imported using the default audio source; change it in Model if necessary. Assign hotkeys in OBS."));
}
void Window::addModel(){
    if(!resolveDirty())return;
    bool ok=false;auto name=QInputDialog::getText(this,T("Новая модель","New model"),T("Название","Name"),QLineEdit::Normal,T("Новая модель","New model"),&ok).trimmed();
    if(ok&&!name.isEmpty()){auto m=store.create(name);if(!store.save(m)){QMessageBox::warning(this,T("Ошибка","Error"),T("Не удалось создать модель.","Could not create model."));return;}models.push_back(std::move(m));activate(int(models.size())-1);}
}
void Window::renameModel(){
    const auto items=library->selectedItems();
    if(items.size()!=1||items.front()->isHidden()||library->row(items.front())!=index){
        QMessageBox::information(this,T("Выбор модели","Model selection"),T("Выберите одну активную модель.","Select one active model."));return;
    }
    bool ok=false;auto name=QInputDialog::getText(this,T("Название","Name"),T("Название","Name"),QLineEdit::Normal,qs(model().name),&ok).trimmed();
    if(ok&&!name.isEmpty()){model().name=name.toStdString();refreshModels();markDirty();}
}
void Window::duplicateModel(){
    const auto items=library->selectedItems();
    if(items.size()!=1||items.front()->isHidden()||library->row(items.front())!=index){
        QMessageBox::information(this,T("Выбор модели","Model selection"),T("Выберите одну активную модель.","Select one active model."));return;
    }
    if(!resolveDirty())return;
    Model copy; if(store.duplicate(model(),copy,qs(model().name)+T(" — копия"," — copy"))){models.push_back(copy);activate(int(models.size())-1);}
    else QMessageBox::warning(this,T("Ошибка","Error"),T("Не удалось скопировать модель.","Could not duplicate the model."));
}
void Window::deleteModel(){
    std::set<std::string> ids;
    for(auto *item:library->selectedItems()){const int row=library->row(item);if(!item->isHidden()&&row>=0&&size_t(row)<models.size())ids.insert(models[size_t(row)].id);}
    if(ids.empty())return;
    // Capture selection before Save/Discard can refresh the library.
    if(!resolveDirty())return;
    for(auto &t:outputs.snapshot())if(ids.count(t.model)){
        QMessageBox::warning(this,T("Модель используется","Model in use"),T("Сначала смените модель в источнике ","First change the model in source ")+t.name);return;
    }
    QStringList names;for(const auto &m:models)if(ids.count(m.id))names.push_back(qs(m.name));
    if(QMessageBox::question(this,T("Удалить модели","Delete models"),
        T("Удалить выбранные модели (%1) и их локальные копии PNG?","Delete selected models (%1) and their local PNG copies?").arg(qulonglong(ids.size()))+"\n\n"+names.join("\n"),
        QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    const auto active=draft.id;QStringList failed;
    for(auto it=models.begin();it!=models.end();){
        if(!ids.count(it->id)){++it;continue;}
        if(!store.remove(*it)){failed.push_back(qs(it->name));++it;continue;}
        it=models.erase(it);
    }
    draft={};dirty=false;
    if(models.empty()){models.push_back(store.create(T("Новая модель","New model")));store.save(models.front());}
    auto it=std::find_if(models.begin(),models.end(),[&](const auto&m){return m.id==active;});
    activate(it==models.end()?std::min(index,int(models.size())-1):int(it-models.begin()));
    if(!failed.isEmpty())QMessageBox::warning(this,T("Не удалось удалить модели","Could not delete models"),failed.join("\n"));
}
void Window::addLevel(int db){
    auto &levels=profile().levels;db=std::clamp(db,-59,0);
    while(db<0&&std::any_of(levels.begin(),levels.end(),[db](auto &l){return l.db==db;}))++db;
    if(std::any_of(levels.begin(),levels.end(),[db](auto &l){return l.db==db;})){
        db=-59;while(db<=0&&std::any_of(levels.begin(),levels.end(),[db](auto &l){return l.db==db;}))++db;
        if(db>0)return; // все уникальные значения с шагом 1 дБ заняты
    }
    auto it=std::lower_bound(levels.begin(),levels.end(),db,[](auto &l,int d){return l.db<d;});
    if(sub())sub()->inheritMarkers=false;
    mark=int(it-levels.begin());Level l;l.db=db;levels.insert(it,l);refreshMarks();refreshEditor();markDirty();
}
void Window::removeLevel(){
    if(!mark)return;
    if(sub())sub()->inheritMarkers=false;
    auto &levels=profile().levels;const int db=levels[mark].db;
    levels.erase(levels.begin()+mark);
    auto uses=[db](const VoiceProfile &p){
        return std::any_of(p.levels.begin(),p.levels.end(),[db](const auto &l){return l.db==db;});
    };
    bool shared=uses(model());
    for(const auto &child:model().submodels)if(!child.inheritMarkers&&uses(child))shared=true;
    for(auto &layer:model().layers){
        if(!shared){layer.markers.erase(db);layer.poses.erase(db);}
        eraseLayerContextMarker(layer,layerState(),db);
        if(!sub())for(const auto &child:model().submodels)if(child.inheritMarkers)eraseLayerContextMarker(layer,child.id,db);
    }
    --mark;refreshMarks();refreshEditor();markDirty();
}
bool Window::moveLevel(int i,int db){
    if(i<0)return false;
    auto &levels=profile().levels;
    if(i>0&&size_t(i)<levels.size()&&db>-60&&levels[i].db!=db){
        auto other=std::find_if(levels.begin(),levels.end(),[db](auto &l){return l.db==db;});
        if(other!=levels.end()){
            const int old=levels[i].db;
            auto swapLevels=[&](VoiceProfile &p){
                for(auto &l:p.levels){if(l.db==old)l.db=db;else if(l.db==db)l.db=old;}
                std::sort(p.levels.begin(),p.levels.end(),[](auto &a,auto &b){return a.db<b.db;});
            };
            mark=int(other-levels.begin());swapLevels(profile());
            if(sub())sub()->inheritMarkers=false;
            else for(auto &child:model().submodels)if(child.inheritMarkers)swapLevels(child);
            for(auto &layer:model().layers){
                if(!sub()){
                    bool a=layer.markers.erase(old),b=layer.markers.erase(db);
                    if(a)layer.markers.insert(db);if(b)layer.markers.insert(old);
                }
                remapLayerContext(layer,layerState(),old,db,true);
                if(!sub())for(const auto &child:model().submodels)if(child.inheritMarkers)remapLayerContext(layer,child.id,old,db,true);
                if(!sub()){
                    auto x=layer.poses.extract(old),y=layer.poses.extract(db);
                    if(x){x.key()=db;layer.poses.insert(std::move(x));}
                    if(y){y.key()=old;layer.poses.insert(std::move(y));}
                }
            }
            refreshMarks();refreshEditor();markDirty();return true;
        }
    }
    const int moved=moveMarker(model(),sub(),size_t(i),db);
    if(moved<0)return false;
    mark=moved;refreshMarks();refreshEditor();markDirty();return true;
}
void Window::importBase(){
    std::string image;Animation clip;
    if(!importMedia(this,store,model(),selectMedia(this),image,clip))return;
    level().image=std::move(image);level().animation=std::move(clip);refreshEditor();markDirty();
}
void Window::ensureOwnBase(){
    if(!sub()||!level().image.empty()||!level().animation.empty())return;
    const auto effective=resolveProfile(model(),sub()->id).levels[size_t(mark)];
    level().image=effective.image;level().animation=effective.animation;level().variations=effective.variations;
}
void Window::addVariations(){
    const auto shown=sub()?resolveProfile(model(),sub()->id).levels[size_t(mark)]:level();
    if(shown.image.empty()||shown.variations.size()>=maxVoiceVariations-1)return;
    const auto paths=QFileDialog::getOpenFileNames(this,T("Добавить вариации PNG","Add PNG variations"),{},T("PNG (*.png)","PNG (*.png)"));
    if(paths.isEmpty())return;
    size_t added=0;
    for(const auto &path:paths){
        if(shown.variations.size()+added>=maxVoiceVariations-1)break;
        const auto file=store.importPng(model(),path);if(file.empty())continue;
        if(!added)ensureOwnBase();
        level().variations.push_back(file);++added;
    }
    if(added){refreshEditor();markDirty();}
    if(added<size_t(paths.size()))QMessageBox::warning(this,T("Вариации","Variations"),
        T("Не все PNG добавлены. Проверьте файлы и лимит (32 вариации вместе с основной).","Some PNGs were not added. Check files and the limit (32 variants including the base)."));
}
void Window::editBaseAnimation(){
    const auto shown=sub()?resolveProfile(model(),sub()->id).levels[size_t(mark)]:level();
    auto result=editAnimation(this,store,model(),shown.animation,shown.image);
    if(!result)return;
    ensureOwnBase();level().animation=std::move(*result);level().image=level().animation.front().image;refreshEditor();markDirty();
}
void Window::addIdle(bool sequence){
    Idle idle;
    if(sequence){
        auto result=editAnimation(this,store,model(),{},{},true);if(!result)return;
        idle.animation=std::move(*result);idle.image=idle.animation.front().image;
    }else if(!importMedia(this,store,model(),selectMedia(this),idle.image,idle.animation))return;
    // Первый собственный IDLE заменяет список родителя.
    if(sub()&&!level().ownIdle){level().idle.clear();level().groupMin=3;level().groupMax=7;}
    level().ownIdle=true;level().idle.push_back(std::move(idle));refreshEditor();markDirty();
}
void Window::editIdleAnimation(size_t index,const Idle &shown){
    auto result=editAnimation(this,store,model(),shown.animation,shown.image,true);
    if(!result)return;ensureOwnIdle();auto &i=level().idle[index];
    i.animation=std::move(*result);i.image=i.animation.front().image;refreshEditor();markDirty();
}
void Window::ensureOwnIdle(){
    if(!sub()||level().ownIdle)return;
    const auto effective=resolveProfile(model(),sub()->id).levels[size_t(mark)];
    auto &l=level();l.idle=effective.idle;l.groupMin=effective.groupMin;l.groupMax=effective.groupMax;l.ownIdle=true;
}
void Window::refreshEditor(){
    if(mode!=1||(section!=0&&section!=1))return;
    const int previousTab=section==1?2:(editorTabs&&editorTabs->currentIndex()==1?1:0);
    if(editor){
        // Старые поля не должны сохранять данные уже выбранной новой модели.
        for(auto *child:editor->findChildren<QObject*>())QObject::disconnect(child,nullptr,this,nullptr);
        editorLayout->removeWidget(editor);editor->hide();editor->deleteLater();
    }
    editor=new QWidget;editorLayout->addWidget(editor);auto *layout=new QVBoxLayout(editor);layout->setContentsMargins(0,0,0,0);layout->setSpacing(4);
    auto *tabs=new EditorTabs;editorTabs=tabs;layout->addWidget(tabs);
    auto *voice=new QWidget;auto *vl=new QVBoxLayout(voice);vl->setContentsMargins(6,6,6,6);vl->setSpacing(4);tabs->addTab(voice,T("Изображения","Images"));
    tabs->tabBar()->setVisible(section==0);
    auto *labelEdit=new QLineEdit(qs(level().label));labelEdit->setMaxLength(64);
    labelEdit->setPlaceholderText(T("Название уровня (необязательно)","Level name (optional)"));vl->addWidget(labelEdit);
    connect(labelEdit,&QLineEdit::editingFinished,this,[this,labelEdit]{
        const auto label=labelEdit->text().trimmed().toStdString();
        if(label!=level().label){level().label=label;refreshMarks();markDirty();}
    });
    const Level shown=sub()?resolveProfile(model(),sub()->id).levels[size_t(mark)]:level();
    const bool inheritedIdle=sub()&&!level().ownIdle&&sub()->defaultImage.empty();
    const bool inheritedBase=sub()&&level().image.empty()&&sub()->defaultImage.empty();
    auto *base=new QHBoxLayout;vl->addLayout(base);base->addWidget(thumbnail(store,model(),shown.image));
    auto *baseLabel=helpLabel(T("Основное PNG","Base PNG")+(inheritedBase?T(" · общие настройки"," · shared"):QString()),T("Картинка отображается, пока активна эта метка и не воспроизводится IDLE.","This image is shown while the marker is active and idle is not playing."));
    inheritedStyle(baseLabel,inheritedBase);base->addWidget(baseLabel,1);button(T("PNG / GIF","PNG / GIF"),base,[this]{importBase();});
        auto *baseActions=new QHBoxLayout;vl->addLayout(baseActions);
    button(T("Редактор кадров","Frame editor"),baseActions,[this]{editBaseAnimation();});
    if(!shown.animation.empty())baseActions->addWidget(new QLabel(QString::number(shown.animation.size())+T(" кадр."," frames")));
    if(sub()&&!level().image.empty())button(T("Вернуть общий PNG","Reset to shared PNG"),baseActions,[this]{level().image.clear();level().animation.clear();level().variations.clear();refreshEditor();markDirty();});
    auto *variationGroup=cardBody(vl,QString("variants/%1/%2").arg(editSub).arg(level().db),
        T("Варианты изображения","Image variants")+" ("+QString::number(shown.variations.size())+")",shown.image);
    auto *variations=new QVBoxLayout(variationGroup);
    variations->addWidget(helpLabel(QString(T("%1 из %2 (включая основное PNG)","%1 of %2 (including base)")).arg(qulonglong(shown.image.empty()?0:shown.variations.size()+1)).arg(qulonglong(maxVoiceVariations)),
        T("Одна вариация отображается как обычно. Режим смены задаётся в общих настройках модели.","One variant behaves as before. Choose the variation mode in general model settings.")));
    for(size_t n=0;n<shown.variations.size();++n){
        auto *row=new QHBoxLayout;variations->addLayout(row);row->addWidget(thumbnail(store,model(),shown.variations[n]));
        row->addWidget(new QLabel(QString(T("Вариация %1","Variant %1")).arg(qulonglong(n+2))),1);
        button(T("Удалить","Remove"),row,[this,n]{
            ensureOwnBase();auto &v=level().variations;if(n>=v.size())return;v.erase(v.begin()+n);refreshEditor();markDirty();
        });
    }
    button(T("+ Вариации PNG","+ PNG variations"),variations,[this]{addVariations();})->setEnabled(!shown.image.empty()&&shown.variations.size()<maxVoiceVariations-1);
    vl->addStretch();
    auto *idlePage=new QWidget;tabs->addTab(idlePage,T("IDLE и реакции","Idle and reactions"));vl=new QVBoxLayout(idlePage);
    if(sub()){
        auto *label=new QLabel(inheritedIdle?T("Анимации · общие настройки","Idle · shared"):T("Собственные анимации","Idle · custom"));
        inheritedStyle(label,inheritedIdle);vl->addWidget(label);
        auto *actions=new QHBoxLayout;vl->addLayout(actions);
        if(level().ownIdle)button(T("Вернуть общие анимации","Reset to shared animations"),actions,[this]{level().ownIdle=false;level().idle.clear();refreshEditor();markDirty();});
        if(!shown.idle.empty()||!level().ownIdle)button(T("Без анимаций","Disable animations"),actions,[this]{level().ownIdle=true;level().idle.clear();refreshEditor();markDirty();});
    }
    auto *modeForm=new QFormLayout;vl->addLayout(modeForm);
    modeForm->addRow(helpLabel(T("Общий таймер анимаций","Shared animation timer"),T("Случайно выбирает один включённый IDLE без отдельного таймера; затем проверяет его шанс. Отдельный таймер исключает событие из общего списка.","Selects one enabled idle without an independent timer, then rolls its chance. Independent events are excluded from the shared list.")));
    {
        auto *a=number(shown.groupMin,.01,86400,.1,2,T(" с"," s")),*b=number(shown.groupMax,.01,86400,.1,2,T(" с"," s"));
        modeForm->addRow(T("Общий интервал от","Shared min interval"),a);modeForm->addRow(T("Общий интервал до","Shared max interval"),b);inheritedStyle(a,inheritedIdle);inheritedStyle(b,inheritedIdle);
        connect(a,&QDoubleSpinBox::editingFinished,this,[this,a,b,initial=shown.groupMin]{if(a->value()==initial&&sub()&&!level().ownIdle)return;const bool copy=sub()&&!level().ownIdle;ensureOwnIdle();level().groupMin=a->value();level().groupMax=std::max(level().groupMin,b->value());b->setValue(level().groupMax);if(copy)refreshEditor();markDirty();});
        connect(b,&QDoubleSpinBox::editingFinished,this,[this,a,b,initial=shown.groupMax]{if(b->value()==initial&&sub()&&!level().ownIdle)return;const bool copy=sub()&&!level().ownIdle;ensureOwnIdle();level().groupMax=b->value();level().groupMin=std::min(level().groupMax,a->value());a->setValue(level().groupMin);if(copy)refreshEditor();markDirty();});
    }
    for(bool automaticGroup:{true,false}){
    vl->addWidget(new QLabel(automaticGroup?T("IDLE (автоматические)","Idle (automatic)"):T("Ручные анимации","Manual animations")));
    for(size_t n=0;n<shown.idle.size();++n){
        const auto &i=shown.idle[n];if(i.automatic!=automaticGroup||(!inactive->isChecked()&&!i.enabled&&i.automatic))continue;auto *card=cardBody(vl,QString("idle/%1/%2/%3").arg(editSub).arg(level().db).arg(qulonglong(n)),
            i.name.empty()?T("Анимация ","Animation ")+QString::number(n+1):qs(i.name),i.image);
        auto *box=new QVBoxLayout(card);box->setContentsMargins(6,4,6,4);box->setSpacing(3);auto *row=new QHBoxLayout;box->addLayout(row);
        row->addWidget(thumbnail(store,model(),i.image));auto *enabled=new QCheckBox(T("Включено","Enabled"));enabled->setChecked(i.enabled);enabled->setToolTip(T("Автоматический запуск. Именованный IDLE можно вызвать кнопкой даже при выключенном автозапуске.","Automatic playback. Named idle can still be triggered manually when automatic playback is off."));row->addWidget(enabled);inheritedStyle(enabled,inheritedIdle);
        auto *name=new QLineEdit(qs(i.name));name->setMaxLength(100);name->setPlaceholderText(T("Название для кнопки","Name for button"));row->addWidget(name,1);inheritedStyle(name,inheritedIdle);
        connect(name,&QLineEdit::editingFinished,this,[this,n,name,initial=i.name]{const auto value=name->text().trimmed().toStdString();if(value==initial)return;ensureOwnIdle();level().idle[n].name=value;refreshEditor();markDirty();});
        connect(enabled,&QCheckBox::toggled,this,[this,n](bool v){const bool copy=sub()&&!level().ownIdle;ensureOwnIdle();level().idle[n].enabled=v;if(copy)refreshEditor();markDirty();});

        auto *options=new EditorTabs;box->addWidget(options);
        auto tab=[&](QString title){auto *page=new QWidget;options->addTab(page,title);return new QVBoxLayout(page);};
        auto *start=tab(T("Запуск","Launch"));
        auto *frames=tab(T("Кадры","Frames"));
        auto *advanced=tab(T("Дополнительно","Advanced"));
        auto *media=new QHBoxLayout;frames->addLayout(media);
        button(T("PNG / GIF","PNG / GIF"),media,[this,n]{std::string image;Animation clip;if(!importMedia(this,store,model(),selectMedia(this),image,clip))return;ensureOwnIdle();auto &i=level().idle[n];i.image=std::move(image);i.animation=std::move(clip);refreshEditor();markDirty();});
        button(T("Редактор кадров","Frame editor"),media,[this,n,i]{editIdleAnimation(n,i);});
        auto *launch=new ScrollSafe<QComboBox>;launch->addItems({T("Авто и вручную","Auto and manual"),T("Авто","Auto"),T("Вручную","Manual")});
        launch->setCurrentIndex(!i.automatic?2:!i.button?1:0);start->addWidget(launch);
        connect(launch,&QComboBox::currentIndexChanged,this,[this,n](int mode){ensureOwnIdle();auto &v=level().idle[n];v.automatic=mode!=2;v.button=mode!=1;markDirty();refreshEditor();});
        auto *stop=new QCheckBox(T("Прерывать при смене уровня","Interrupt on level change"));stop->setChecked(i.interrupt);advanced->addWidget(stop);
        connect(stop,&QCheckBox::toggled,this,[this,n](bool on){ensureOwnIdle();level().idle[n].interrupt=on;markDirty();});
        auto *keep=new QCheckBox(T("Оставить основной PNG под объектами","Keep base under objects"));keep->setChecked(i.keepBase);frames->addWidget(keep);
        connect(keep,&QCheckBox::toggled,this,[this,n](bool on){ensureOwnIdle();level().idle[n].keepBase=on;markDirty();});
        auto *independent=new QCheckBox(T("Отдельный таймер","Independent timer"));independent->setChecked(i.independent);start->addWidget(independent);inheritedStyle(independent,inheritedIdle);
        connect(independent,&QCheckBox::toggled,this,[this,n](bool value){ensureOwnIdle();level().idle[n].independent=value;refreshEditor();markDirty();});
        auto *form=new QFormLayout;start->addLayout(form);
        if(i.independent){
            auto *a=number(i.minSeconds,.01,86400,.1,2,T(" с"," s")),*b=number(i.maxSeconds,.01,86400,.1,2,T(" с"," s"));
            form->addRow(T("Интервал от","Min interval"),a);form->addRow(T("Интервал до","Max interval"),b);inheritedStyle(a,inheritedIdle);inheritedStyle(b,inheritedIdle);
            connect(a,&QDoubleSpinBox::editingFinished,this,[this,n,a,b,initial=i.minSeconds]{const bool copy=sub()&&!level().ownIdle;if(copy&&a->value()==initial)return;ensureOwnIdle();auto &i=level().idle[n];i.minSeconds=a->value();i.maxSeconds=std::max(i.minSeconds,b->value());b->setValue(i.maxSeconds);if(copy)refreshEditor();markDirty();});
            connect(b,&QDoubleSpinBox::editingFinished,this,[this,n,a,b,initial=i.maxSeconds]{const bool copy=sub()&&!level().ownIdle;if(copy&&b->value()==initial)return;ensureOwnIdle();auto &i=level().idle[n];i.maxSeconds=b->value();i.minSeconds=std::min(i.maxSeconds,a->value());a->setValue(i.minSeconds);if(copy)refreshEditor();markDirty();});
        }
        auto *d=number(i.duration,.01,86400,.01,2,T(" с"," s"));
        auto *chance=new ScrollSafe<QSpinBox>;chance->setRange(0,100);chance->setSuffix(" %");chance->setValue(i.chance);chance->setKeyboardTracking(false);
        if(i.animation.empty())form->addRow(T("Длительность","Duration"),d);
        else {delete d;d=nullptr;form->addRow(T("Анимация","Animation"),new QLabel(QString(T("%1 кадр. · %2 s","%1 frames · %2 s")).arg(i.animation.size()).arg(animationDuration(i.animation),0,'f',2)));}
        form->addRow(T("Шанс","Chance"),chance);if(d)inheritedStyle(d,inheritedIdle);inheritedStyle(chance,inheritedIdle);
        if(d)connect(d,&QDoubleSpinBox::editingFinished,this,[this,n,d,initial=i.duration]{const bool copy=sub()&&!level().ownIdle;if(copy&&d->value()==initial)return;ensureOwnIdle();level().idle[n].duration=d->value();if(copy)refreshEditor();markDirty();});
        connect(chance,&QSpinBox::editingFinished,this,[this,n,chance,initial=i.chance]{const bool copy=sub()&&!level().ownIdle;if(copy&&chance->value()==initial)return;ensureOwnIdle();level().idle[n].chance=chance->value();if(copy)refreshEditor();markDirty();});
        auto *destination=new ScrollSafe<QComboBox>;
        for(const auto &l:profile().levels)if(l.db!=level().db)
            destination->addItem((l.label.empty()?QString::number(l.db)+T(" дБ"," dB"):qs(l.label)),l.db);
        advanced->addWidget(destination);
        button(T("Копировать на уровень","Copy to level"),advanced,[this,destination,n]{
            const int db=destination->currentData().toInt();
            auto item=resolveProfile(model(),sub()?sub()->id:std::string{}).levels[size_t(mark)].idle.at(n);
            for(auto &l:profile().levels)if(l.db==db){
                if(sub()&&!l.ownIdle){
                    const auto resolved=resolveProfile(model(),sub()->id);
                    for(const auto &parent:resolved.levels)if(parent.db==db)l.idle=parent.idle;
                }
                l.ownIdle=true;l.idle.push_back(item);markDirty();break;
            }
        })->setEnabled(destination->count()>0);
        auto *removeRow=new QHBoxLayout;box->addLayout(removeRow);removeRow->addStretch();
        button(T("Удалить анимацию","Delete animation"),removeRow,[this,n]{
            if(QMessageBox::question(this,T("Удалить анимацию","Delete animation"),T("Удалить эту анимацию из черновика?","Delete this idle from the draft?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
            ensureOwnIdle();auto &v=level().idle;v.erase(v.begin()+n);refreshEditor();markDirty();
        });
    }
    }
        auto *addRow=new QHBoxLayout;vl->addLayout(addRow);
    button(inheritedIdle?T("+ Своя анимация PNG/GIF","+ Custom idle PNG/GIF"):T("+ Анимация PNG/GIF","+ PNG/GIF animation"),addRow,[this]{addIdle();});
    button(T("+ Анимация из кадров","+ Frame animation"),addRow,[this]{addIdle(true);});vl->addStretch();
    auto *settings=new QWidget;tabs->addTab(settings,T("Эффекты и голос","Effects and voice"));auto *form=new QFormLayout(settings);
    tabs->setTabVisible(2,section==1);
    // Отдельный бит на параметр: изменение поля не замораживает соседние значения.
    auto field=[this,&form](QString title,double &target,double parent,Override bit,double lo,double hi,double step,int decimals,QString suffix,QString tip){
        const bool inherited=sub()&&!(sub()->overrides&bit);
        auto *w=number(inherited?parent:target,lo,hi,step,decimals,suffix);inheritedStyle(w,inherited);
        auto *row=new QHBoxLayout;row->addWidget(w,1);form->addRow(helpLabel(title,tip),row);
        QPushButton *reset=nullptr;
        if(sub()){
            reset=button(T("Сброс","Reset"),row,[this,w,parent,bit]{sub()->overrides&=~uint32_t(bit);{QSignalBlocker guard(w);w->setValue(parent);}inheritedStyle(w,true);markDirty();});
            reset->setEnabled(!inherited);
            connect(reset,&QPushButton::clicked,w,[reset]{reset->setEnabled(false);});
        }
        connect(w,qOverload<double>(&QDoubleSpinBox::valueChanged),this,[this,w,reset,p=&target,bit](double v){*p=v;if(sub())sub()->overrides|=bit;inheritedStyle(w,false);if(reset)reset->setEnabled(true);markDirty();});
    };
    auto choice=[this,&form](QString title,QStringList items,int value,int parent,Override bit,QString tip,std::function<void(int)> set){
        const bool child=sub()!=nullptr;
        auto *w=new ScrollSafe<QComboBox>;
        if(child)w->addItem(T("Общие настройки: ","Shared: ")+items.value(parent));
        w->addItems(items);
        w->setCurrentIndex(child?((sub()->overrides&bit)?value+1:0):value);
        inheritedStyle(w,child&&w->currentIndex()==0);form->addRow(helpLabel(title,tip),w);
        connect(w,qOverload<int>(&QComboBox::currentIndexChanged),this,[this,w,child,bit,set](int v){
            if(child&&v==0)sub()->overrides&=~uint32_t(bit);
            else {set(v-(child?1:0));if(child)sub()->overrides|=bit;}
            inheritedStyle(w,child&&v==0);markDirty();
        });
    };
    auto &m=profile();auto &e=m.effects;const auto &p=model();const auto &pe=p.effects;
    auto *outer=form;
    auto group=[outer,&form](QString label){auto *box=new QGroupBox(label);outer->addRow(box);form=new QFormLayout(box);form->setContentsMargins(6,3,6,5);form->setVerticalSpacing(4);};
    if(sub()){auto *hint=new QLabel(T("Серые значения используют общие настройки основной модели. Измените поле, чтобы задать индивидуальное значение; Сброс вернёт общие настройки.","Gray values use shared base model settings. Edit a field for a custom value; Reset restores the shared settings."));hint->setWordWrap(true);outer->addRow(hint);}
    group(T("Громкость (сразу)","Voice (live)"));
    form->addRow(helpLabel(T("В эфире до сохранения или отмены","Live until Save or Discard"),T("Сглаживание, задержка и стабилизация переключения действуют сразу. При отмене черновика восстанавливаются сохранённые настройки. Новая эмоция и метки действуют только после сохранения.","Smoothing, release and switching stability apply immediately. Discard restores saved settings. New emotions and markers apply only after Save.")));
    field(T("Сглаживание спада громкости","Fall smoothing"),m.smooth,p.smooth,Smooth,0,2,.01,2,T(" с"," s"),T("Смягчает спад громкости.","Smooths falling volume."));
    field(T("Задержка перехода на тихий уровень","Switch-down delay"),m.release,p.release,Release,0,3,.01,2,T(" с"," s"),T("Сколько ждать перед переходом к более тихой метке.","How long to wait before switching to a quieter marker."));
    field(T("Стабилизация переключения","Switching stability"),m.hysteresis,p.hysteresis,Hysteresis,0,10,.5,1,T(" дБ"," dB"),T("Запас ниже текущего порога, чтобы при небольших скачках громкости изображение не переключалось туда и обратно.","Margin below the current threshold to prevent rapid back-and-forth switching."));
    const QStringList offOn{T("Выключено","Off"),T("Включено","On")};
    const QStringList modes{T("Постоянное","Always"),T("При разговоре","While speaking"),T("По громкости","By volume")};
    const QString modeTip=T("Постоянное — работает в тишине; при разговоре — после первой голосовой метки; по громкости — усиливается при более громком голосе.","Always works in silence; speaking starts above the first voice marker; by volume increases intensity with louder speech.");
    group(T("Дыхание","Breathing"));
    choice(T("Дыхание","Breathing"),offOn,e.breath,pe.breath,Breath,T("Плавное изменение масштаба PNG.","Gently scales the PNG."),[this](int v){profile().effects.breath=v!=0;});
    field(T("Амплитуда дыхания","Breath amplitude"),e.breathPercent,pe.breathPercent,BreathPercent,0,5,.1,1," %",T("Максимальное увеличение размера персонажа.","Maximum increase in character size."));
    field(T("Период дыхания","Breath period"),e.breathPeriod,pe.breathPeriod,BreathPeriod,1,10,.1,1,T(" с"," s"),T("Продолжительность полного вдоха и выдоха.","Duration of a full inhale and exhale."));
    field(T("Раскачивание","Sway"),e.breathAngle,pe.breathAngle,BreathAngle,0,5,.1,1,"°",T("Небольшой наклон влево-вправо вокруг нижнего центра. 0 отключает раскачивание.","Small rotation around bottom center. 0 disables sway."));
    choice(T("Режим дыхания","Breathing mode"),modes,e.breathMode,pe.breathMode,BreathMode,modeTip,[this](int v){profile().effects.breathMode=v;});
    group(T("Дрожание","Shake"));
    choice(T("Дрожание","Shake"),offOn,e.shake,pe.shake,Shake,T("Синусоидальное смещение PNG без перерисовки текстур.","Sinusoidal PNG movement without regenerating textures."),[this](int v){profile().effects.shake=v!=0;});
    field(T("Амплитуда дрожания","Shake amplitude"),e.shakePixels,pe.shakePixels,ShakePixels,0,15,1,1," px",T("Максимальное смещение в пикселях холста.","Maximum movement in canvas pixels."));
    field(T("Частота дрожания","Shake frequency"),e.shakeHz,pe.shakeHz,ShakeHz,1,30,1,1,T(" Гц"," Hz"),T("Число колебаний в секунду.","Oscillations per second."));
    choice(T("Режим дрожания","Shake mode"),modes,e.shakeMode,pe.shakeMode,ShakeMode,modeTip,[this](int v){profile().effects.shakeMode=v;});
    tabs->setCurrentIndex(previousTab);

}
QWidget *Window::cardBody(QVBoxLayout *list,QString key,QString title,const std::string &file){
    auto *frame=new QWidget;frame->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Maximum);list->addWidget(frame,0,Qt::AlignTop);
    auto *layout=new QVBoxLayout(frame);layout->setContentsMargins(2,2,2,2);layout->setAlignment(Qt::AlignTop);
    auto *row=new QHBoxLayout;layout->addLayout(row);
    if(!file.empty()){auto *icon=thumbnail(store,model(),file);icon->setFixedSize(30,30);icon->setScaledContents(true);row->addWidget(icon);}
    if(!file.empty()&&!QFileInfo(store.imagePath(model(),file)).isFile())title.prepend("⚠ ");
    auto *toggle=new QPushButton;toggle->setCheckable(true);toggle->setProperty("item",true);
    toggle->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);row->addWidget(toggle,1);
    auto *body=new QWidget;body->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Maximum);layout->addWidget(body);
    const auto path=store.root()+"/editor.ini";
    key="expanded/"+qs(model().id)+"/"+key;
    auto show=[frame,body,toggle,title](bool open){
        body->setVisible(open);toggle->setText((open?"▾  ":"▸  ")+title);
        toggle->setToolTip((open?T("Свернуть","Collapse"):T("Развернуть","Expand"))+" · "+title);
        // Neither a hidden animation editor nor its prior size may reserve vertical space.
        frame->setMaximumHeight(open?QWIDGETSIZE_MAX:std::max(30,toggle->sizeHint().height())+4);
        frame->layout()->invalidate();frame->updateGeometry();
        if(auto *parent=frame->parentWidget();parent&&parent->layout()){
            parent->layout()->invalidate();parent->updateGeometry();
        }
    };
    toggle->setProperty("itemKey",key);toggle->setObjectName("foldToggle");toggle->setAccessibleName(title);
    toggle->setChecked(QSettings(path,QSettings::IniFormat).value(key,false).toBool());show(toggle->isChecked());
    connect(toggle,&QPushButton::toggled,body,[this,show,path,key](bool on){
        show(on);QSettings(path,QSettings::IniFormat).setValue(key,on);
        if(!on&&dragLayer>=0&&size_t(dragLayer)<draft.layers.size()){
            auto id=qs(draft.layers[size_t(dragLayer)].id);
            if(key.endsWith("/layer/"+id)||key.endsWith("/layerPlacement/"+id)||key.endsWith("/layerMarkers/"+id)){
                dragLayer=-1;draggingPart=false;preview->unsetCursor();
            }
        }
    });
    return body;
}

void Window::addEmotion(){
    bool ok=false;const auto name=QInputDialog::getText(this,T("Новая эмоция","New emotion"),T("Название","Name"),QLineEdit::Normal,T("Эмоция","Emotion"),&ok).trimmed();
    if(!ok||name.isEmpty())return;
    // Скопировать параметры для будущего переопределения, но PNG наследуются по умолчанию.
    Submodel s;static_cast<VoiceProfile&>(s)=model();s.levels.clear();
    s.id=QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();s.name=name.toStdString();
    syncMarkers(model(),s);selectEditor(-1);model().submodels.push_back(std::move(s));
    markDirty();selectEditor(int(model().submodels.size())-1);
}
void Window::addLayer(bool sequence){
    Layer l;l.part=section==3;l.enabled=l.part;l.id=QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
    l.name=((l.part?T("Часть ","Part "):T("Аксессуар ","Accessory "))+QString::number(model().layers.size()+1)).toStdString();
    if(sequence){
        auto result=editAnimation(this,store,model(),{},{},false,&l,allLayerMarks?-60:level().db,sub()?sub()->id:std::string{});if(!result||result->empty())return;
        l.animation=std::move(*result);l.image=l.animation.front().image;
    }else if(!importMedia(this,store,model(),selectMedia(this),l.image,l.animation))return;
    model().layers.push_back(std::move(l));refreshLayers();markDirty();refreshStudio();
}
void Window::anchorDialog(size_t n){
        QDialog dlg(this);dlg.setWindowTitle(T("Поправка при активной части","Offset for active part"));
        auto *form=new QFormLayout(&dlg);auto *target=new QComboBox;
        auto anchors=draft.layers[n].anchors;
        for(auto &v:draft.layers)if(v.id!=draft.layers[n].id)target->addItem(qs(v.name),qs(v.id));
        form->addRow(T("Вариант","Variant"),target);
        auto *on=new QCheckBox(T("Использовать привязку","Use anchor"));form->addRow(on);
        auto *x=number(0,-8192,8192,1,1),*y=number(0,-8192,8192,1,1);
        auto *s=number(100,1,400,1,1),*a=number(0,-360,360,1,1);
        form->addRow("X",x);form->addRow("Y",y);form->addRow("%",s);form->addRow("°",a);
        auto key=[&]{return target->currentData().toString().toStdString();};
        auto load=[&]{
            QSignalBlocker bx(x),by(y),bs(s),ba(a),bo(on);
            bool exists=anchors.count(key());on->setChecked(exists);auto p=exists?anchors.at(key()):Pose{};
            x->setValue(p.x);y->setValue(p.y);s->setValue(p.scale*100);a->setValue(p.angle);
            for(auto *w:{x,y,s,a})w->setEnabled(exists);
        };
        auto save=[&]{anchors[key()]={x->value(),y->value(),s->value()/100,a->value()};};
        for(auto *w:{x,y,s,a})connect(w,&QDoubleSpinBox::valueChanged,&dlg,save);
        connect(on,&QCheckBox::toggled,&dlg,[&](bool active){if(active)save();else anchors.erase(key());load();});
        connect(target,&QComboBox::currentIndexChanged,&dlg,load);load();
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);form->addRow(buttons);
        connect(buttons,&QDialogButtonBox::accepted,&dlg,&QDialog::accept);connect(buttons,&QDialogButtonBox::rejected,&dlg,&QDialog::reject);
        if(dlg.exec()==QDialog::Accepted){draft.layers[n].anchors=std::move(anchors);markDirty();}
}
void Window::layerOptions(QVBoxLayout *box,size_t n){
    const auto &layer=model().layers[n];
    auto *groupBody=cardBody(box,"layerGroup/"+qs(layer.id),T("Группа и эффекты","Group and effects"),{});
    auto *groupLayout=new QVBoxLayout(groupBody);groupLayout->setContentsMargins(4,4,4,4);
    auto *groupRow=new QHBoxLayout;groupLayout->addLayout(groupRow);
    auto *group=new QLineEdit(qs(layer.group));group->setMaxLength(80);
    group->setPlaceholderText(T("Группа, например Волосы","Group, e.g. Hair"));groupRow->addWidget(group);
    auto *single=new QCheckBox(T("Один вариант","Exclusive"));groupRow->addWidget(single);
    single->setChecked(layer.exclusive);
    connect(group,&QLineEdit::editingFinished,this,[this,n,group,single]{
        auto &l=model().layers[n];auto key=group->text().trimmed().toStdString();if(l.group==key)return;
        l.group=key;
        for(auto &other:model().layers)if(&other!=&l&&other.group==key){l.exclusive=other.exclusive;break;}
        QSignalBlocker block(single);single->setChecked(l.exclusive);markDirty();
    });
    connect(single,&QCheckBox::toggled,this,[this,n](bool on){
        auto &l=model().layers[n];l.exclusive=on;
        if(!l.group.empty())for(auto &other:model().layers)if(other.group==l.group)other.exclusive=on;
        markDirty();refreshLayers();
    });
    auto *motion=new QHBoxLayout;groupLayout->addLayout(motion);
    auto follow=[&](QString text,bool Layer::*flag){
        auto *w=new QCheckBox(text);motion->addWidget(w);w->setChecked(layer.*flag);
        connect(w,&QCheckBox::toggled,this,[this,n,flag](bool on){model().layers[n].*flag=on;markDirty();});
    };
    follow(T("Дрожание","Shake"),&Layer::followShake);
    follow(T("Дыхание","Breathing"),&Layer::followBreath);
    follow(T("Качание","Sway"),&Layer::followSway);
    auto *markers=cardBody(box,"layerMarkers/"+qs(layer.id),T("Метки и положение","Markers and placement"),{});
    auto *layout=new QVBoxLayout(markers);layout->setContentsMargins(4,4,4,4);
    auto *only=new QCheckBox(T("Общий фильтр: только выбранные метки","Shared filter: only selected markers"));
    only->setChecked(layer.restricted);only->setToolTip(T("Ограничение действует во всех состояниях и имеет приоритет над индивидуальной видимостью.","Applies in every state and takes precedence over custom visibility."));layout->addWidget(only);
    auto *choices=new QWidget;layout->addWidget(choices);
    auto *grid=new QGridLayout(choices);choices->setVisible(layer.restricted);
    connect(only,&QCheckBox::toggled,this,[this,n,choices](bool on){
        model().layers[n].restricted=on;choices->setVisible(on);markDirty();
    });
    std::set<int> dbs;
    for(const auto &l:model().levels)dbs.insert(l.db);
    for(const auto &sub:model().submodels)for(const auto &l:sub.levels)dbs.insert(l.db);
    int pos=0;
    for(int db:dbs){
        auto *check=new QCheckBox(QString::number(db)+T(" дБ"," dB"));grid->addWidget(check,pos/3,pos%3);++pos;
        check->setChecked(layer.markers.count(db)!=0);
        connect(check,&QCheckBox::toggled,this,[this,n,db](bool on){
            auto &set=model().layers[n].markers;if(on)set.insert(db);else set.erase(db);markDirty();
        });
    }
    const auto state=layerState();const auto scope=layerScope();
    const auto contextName=(sub()?qs(sub()->name):T("Основная модель","Base model"))+
        (scope?QString(" / ")+QString::number(*scope)+T(" дБ"," dB"):T(" / Все метки · холст: молчание"," / All levels · canvas: silence"));
    auto *scopeLabel=new QLabel(contextName);scopeLabel->setWordWrap(true);scopeLabel->setObjectName("objectEditScope");layout->addWidget(scopeLabel);
    auto *visibility=new ScrollSafe<QComboBox>;visibility->setObjectName("contextVisibility");
    visibility->addItem(T("Общие настройки","Use shared settings"),0);visibility->addItem(T("Показать","Show"),1);visibility->addItem(T("Скрыть","Hide"),2);
    const auto c=layer.contexts.find(state);
    if(c!=layer.contexts.end()){
        std::optional<bool> value=scope?(c->second.visibility.count(*scope)?std::optional<bool>{c->second.visibility.at(*scope)}:std::nullopt):c->second.allVisible;
        if(value.has_value())visibility->setCurrentIndex(*value?1:2);
    }
    layout->addWidget(helpLabel(T("Видимость в выбранном состоянии","Visibility in the active state"),T("Индивидуальная настройка появления объекта. Горячая клавиша временно меняет видимость.","Custom visibility in this state. A hotkey temporarily changes visibility.")));
    layout->addWidget(visibility);
    if(layer.restricted&&(scope?!layer.allows(*scope):true)){
        auto *warning=new QLabel(T("Общий фильтр меток может блокировать показ объекта.","The shared marker filter can prevent this object from being shown."));warning->setWordWrap(true);layout->addWidget(warning);
    }
    connect(visibility,&QComboBox::activated,this,[this,n,state,scope](int choice){
        auto &l=model().layers[n];if(choice==0)resetLayerVisibility(l,state,scope);else setLayerVisibility(l,state,scope,choice==1);
        markDirty();
    });
    const auto p=editingPose(layer);auto *form=new QFormLayout;layout->addLayout(form);
    auto *x=number(p.x,-8192,8192,1,1," px"),*y=number(p.y,-8192,8192,1,1," px");
    auto *scale=number(p.scale*100,1,400,1,1," %"),*angle=number(p.angle,-180,180,1,1,"°");
    x->setObjectName("contextX");y->setObjectName("contextY");scale->setObjectName("contextScale");angle->setObjectName("contextAngle");
    form->addRow("X",x);form->addRow("Y",y);form->addRow(T("Масштаб","Scale"),scale);form->addRow(T("Поворот","Rotation"),angle);
    auto *source=new QLabel;source->setObjectName("contextPoseSource");layout->addWidget(source);
    auto showSource=[this,n,state,scope,source,x,y,scale,angle]{
        const auto &l=model().layers[n];const bool own=hasLayerPose(l,state,scope);
        const auto c=l.contexts.find(state);
        const bool varies=!scope&&(state.empty()?!l.poses.empty():c!=l.contexts.end()&&!c->second.poses.empty());
        source->setText(varies?T("Разные положения на метках","Different placements across levels"):own?T("Индивидуальная настройка","Custom setting"):T("Использовать общие настройки","Use shared settings"));
        for(auto *w:{x,y,scale,angle})inheritedStyle(w,!own);
    };
    showSource();
    auto bindField=[this,n,state,scope,showSource,&layer](QDoubleSpinBox *w,double Pose::*member,double factor){
        w->setEnabled(!layer.locked);
        connect(w,&QDoubleSpinBox::editingFinished,this,[this,n,state,scope,w,member,factor,shown=w->value(),showSource]() mutable {
            if(w->value()==shown)return;
            shown=w->value();auto &l=model().layers[n];auto next=editingPose(l);next.*member=shown/factor;
            setLayerPose(l,state,scope,next);markDirty();showSource();
        });
    };
    bindField(x,&Pose::x,1);bindField(y,&Pose::y,1);bindField(scale,&Pose::scale,100);bindField(angle,&Pose::angle,1);
    auto *row=new QHBoxLayout;layout->addLayout(row);
    button(T("Сброс положения","Reset placement"),row,[this,n,state,scope]{resetLayerPose(model().layers[n],state,scope);markDirty();refreshLayers();})->setEnabled(!layer.locked);
    button(T("Копировать","Copy"),row,[this,n]{copiedPose=editingPose(model().layers[n]);});
    button(T("Вставить","Paste"),row,[this,n,state,scope]{if(copiedPose){setLayerPose(model().layers[n],state,scope,*copiedPose);markDirty();refreshLayers();}})->setEnabled(!layer.locked);
    auto *animations=cardBody(box,"layerAnimation/"+qs(layer.id),
        T("Анимация слоя","Layer animation")+" ("+QString::number(layer.events.size())+")",{});
    auto *animationLayout=new QVBoxLayout(animations);animationLayout->setContentsMargins(4,4,4,4);
    animationLayout->addWidget(helpLabel(T("Цикличная анимация","Loop animation"),
        T("Кадры повторяются всё время, пока слой виден. События ниже проигрываются отдельно по таймеру или для теста.",
          "Frames loop whenever the layer is visible. Events below play separately by timer or for testing.")));
    auto *loopRow=new QHBoxLayout;animationLayout->addLayout(loopRow);
    button(T("Кадры цикличной анимации","Loop frames"),loopRow,[this,n]{
        auto &l=model().layers[n];auto result=editAnimation(this,store,model(),l.animation,l.image,false,&l,allLayerMarks?-60:level().db,sub()?sub()->id:std::string{});
        if(!result||result->empty())return;
        l.animation=std::move(*result);l.image=l.animation.front().image;refreshLayers();markDirty();
    })->setObjectName("layerLoopFrames");
    if(!layer.animation.empty())button(T("Убрать цикл","Remove loop"),loopRow,[this,n]{
        model().layers[n].animation.clear();refreshLayers();markDirty();
    });
    for(bool automaticGroup:{true,false}){
    animationLayout->addWidget(new QLabel(automaticGroup?T("IDLE (автоматические)","Idle (automatic)"):T("Ручные анимации","Manual animations")));
    for(size_t j=0;j<layer.events.size();++j){
        const auto &e=layer.events[j];if(e.automatic!=automaticGroup)continue;
        auto event=[this,n,j]() -> LayerIdle& {return model().layers[n].events[j];};
        auto *group=cardBody(animationLayout,"event/"+qs(layer.id)+"/"+QString::number(j),e.name.empty()?T("Событие ","Event ")+QString::number(j+1):qs(e.name),e.image);
        auto *rows=new QVBoxLayout(group);
        auto *eventName=new QLineEdit(qs(e.name));eventName->setPlaceholderText(T("Название события","Event name"));eventName->setMaxLength(100);rows->addWidget(eventName);
        connect(eventName,&QLineEdit::editingFinished,this,[this,event,eventName]{
            auto name=eventName->text().trimmed().toStdString();if(event().name==name)return;
            event().name=std::move(name);markDirty();refreshLayers();
        });
        auto *media=new QHBoxLayout;rows->addLayout(media);
        button("PNG / GIF",media,[this,event]{
            LayerIdle tmp;if(!importMedia(this,store,model(),selectMedia(this),tmp.image,tmp.animation))return;
            event().image=tmp.image;event().animation=std::move(tmp.animation);refreshLayers();markDirty();
        });
        button(T("Редактор кадров события","Event frame editor"),media,[this,event,n]{
            auto result=editAnimation(this,store,model(),event().animation,event().image,false,&model().layers[n],allLayerMarks?-60:level().db,sub()?sub()->id:std::string{});
            if(!result||result->empty())return;
            event().animation=std::move(*result);event().image=event().animation.front().image;refreshLayers();markDirty();
        });
        auto flag=[&](QString text,bool LayerIdle::*member){
            auto *w=new QCheckBox(text);rows->addWidget(w);w->setChecked(e.*member);
            connect(w,&QCheckBox::toggled,this,[this,event,member](bool on){event().*member=on;markDirty();});
        };
        auto *automatic=new QCheckBox(T("IDLE (автоматический запуск)","Idle (automatic launch)"));automatic->setChecked(e.automatic);rows->addWidget(automatic);
        connect(automatic,&QCheckBox::toggled,this,[this,event](bool on){event().automatic=on;markDirty();refreshLayers();});
        flag(T("Включено","Enabled"),&LayerIdle::enabled);
        flag(T("Показывать и на скрытом слое","Reveal hidden layer"),&LayerIdle::reveal);
        flag(T("Продолжать при смене метки","Continue across markers"),&LayerIdle::keep);
        auto *fields=new QFormLayout;rows->addLayout(fields);
        auto *lo=number(e.minSeconds,.01,86400,.1,2," s"),*hi=number(e.maxSeconds,e.minSeconds,86400,.1,2," s");
        fields->addRow(T("Интервал от","Interval min"),lo);fields->addRow(T("До","Max"),hi);fields->setRowVisible(lo,e.automatic);fields->setRowVisible(hi,e.automatic);
        connect(lo,&QDoubleSpinBox::valueChanged,this,[this,event,hi](double v){event().minSeconds=v;hi->setMinimum(v);markDirty();});
        connect(hi,&QDoubleSpinBox::valueChanged,this,[this,event](double v){event().maxSeconds=v;markDirty();});
        if(e.animation.empty()){
            auto *duration=number(e.duration,.01,86400,.01,2," s");fields->addRow(T("Длительность","Duration"),duration);
            connect(duration,&QDoubleSpinBox::valueChanged,this,[this,event](double v){event().duration=v;markDirty();});
        }
        auto *chance=number(e.chance,0,100,1,0," %");fields->addRow(T("Шанс","Chance"),chance);fields->setRowVisible(chance,e.automatic);
        connect(chance,&QDoubleSpinBox::valueChanged,this,[this,event](double v){event().chance=int(v);markDirty();});
        button(T("Удалить анимацию","Delete animation"),rows,[this,n,j]{
            if(QMessageBox::question(this,"IDLE",T("Удалить событие?","Delete event?"))!=QMessageBox::Yes)return;
            auto &events=model().layers[n].events;events.erase(events.begin()+j);refreshLayers();markDirty();
        });
    }
    }
    button(T("+ Событие слоя","+ Layer event"),animationLayout,[this,n]{
        LayerIdle e;if(!importMedia(this,store,model(),selectMedia(this),e.image,e.animation))return;
        model().layers[n].events.push_back(std::move(e));refreshLayers();markDirty();
    });
}
std::set<std::string> Window::selectedObjects() const {
    std::set<std::string> ids;
    if(objectList)for(auto *item:objectList->selectedItems())ids.insert(item->data(Qt::UserRole).toString().toStdString());
    return ids;
}
void Window::deleteSelectedObjects(){
    const auto ids=selectedObjects();if(ids.empty())return;
    if(QMessageBox::question(this,T("Удалить объекты","Delete objects"),
        T("Удалить выбранные объекты (%1) из черновика?","Delete selected objects (%1) from the draft?").arg(qulonglong(ids.size())),
        QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    for(auto &l:draft.layers){if(ids.count(l.parent))l.parent.clear();for(const auto &id:ids)l.anchors.erase(id);}
    for(auto &[name,look]:draft.looks)for(const auto &id:ids)look.erase(id);
    draft.layers.erase(std::remove_if(draft.layers.begin(),draft.layers.end(),[&](const auto &l){return ids.count(l.id);}),draft.layers.end());
    revealLayer.clear();preview->solo.clear();markDirty();refreshLayers();
}
void Window::moveSelectedObjects(int direction){
    const auto ids=selectedObjects();if(ids.empty())return;
    auto &layers=draft.layers;
    if(direction<0){
        for(size_t n=1;n<layers.size();++n)if(ids.count(layers[n].id)&&!ids.count(layers[n-1].id))std::swap(layers[n],layers[n-1]);
    }else if(layers.size()>1){
        for(size_t n=layers.size()-1;n>0;--n)if(ids.count(layers[n-1].id)&&!ids.count(layers[n].id))std::swap(layers[n-1],layers[n]);
    }
    markDirty();refreshLayers();
}
void Window::refreshLayers(bool rebuildList){
    if(mode!=1||(section!=2&&section!=3))return;
    draggingPart=false;
    dragLayer=-1;preview->unsetCursor();
    if(layerPanel){
        for(auto *child:layerPanel->findChildren<QObject*>())QObject::disconnect(child,nullptr,this,nullptr);
        layerLayout->removeWidget(layerPanel);layerPanel->hide();layerPanel->deleteLater();
    }
    // Keep a single inspector, independent of how many items are in the list.
    auto selected=selectedObjects();const auto prior=objectList->currentItem()?objectList->currentItem()->data(Qt::UserRole).toString():QString();
    QString primary;
    {
        QSignalBlocker block(objectList);
        if(rebuildList){objectList->clear();
        for(const auto &l:draft.layers){
            const auto context=l.contexts.find(layerState());
            const bool individual=hasLayerPose(l,layerState(),layerScope())||(!layerScope()&&context!=l.contexts.end()&&(!context->second.poses.empty()||!context->second.visibility.empty()))||
                (context!=l.contexts.end()&&(layerScope()?context->second.visibility.count(*layerScope())!=0:context->second.allVisible.has_value()));
            auto *item=new QListWidgetItem(qs(l.name)+(l.part?T(" · часть"," · part"):T(" · аксессуар"," · accessory"))+(individual&&sub()?QString("  •"):QString()),objectList);
            item->setData(Qt::UserRole,qs(l.id));
            if(!l.image.empty())item->setIcon(QIcon(store.imagePath(draft,l.image)));
            if(!l.parent.empty()){
                const auto parent=std::find_if(draft.layers.begin(),draft.layers.end(),[&](const auto &v){return v.id==l.parent;});
                if(parent!=draft.layers.end())item->setToolTip(T("Прикреплено к: ","Attached to: ")+qs(parent->name));
            }
            item->setSelected(selected.count(l.id)!=0);
        }
        }
        QListWidgetItem *item=nullptr;
        for(auto *v:objectList->selectedItems())if(v->data(Qt::UserRole).toString()==prior){item=v;break;}
        if(!item&&!objectList->selectedItems().empty())item=objectList->selectedItems().front();
        if(!item&&rebuildList&&objectList->count()){
            for(int j=0;j<objectList->count();++j){auto *v=objectList->item(j);const auto id=v->data(Qt::UserRole).toString();
                auto it=std::find_if(draft.layers.begin(),draft.layers.end(),[&](const auto &l){return qs(l.id)==id;});
                if(it!=draft.layers.end()&&it->part==(section==3)){item=v;break;}}
            if(!item)item=objectList->item(0);item->setSelected(true);
        }
        if(item){objectList->setCurrentItem(item,QItemSelectionModel::NoUpdate);primary=item->data(Qt::UserRole).toString();}
    }
    layerPanel=new QWidget;layerLayout->addWidget(layerPanel);
    auto *list=new QVBoxLayout(layerPanel);list->setContentsMargins(0,0,0,0);list->setSpacing(5);
    if(draft.layers.empty())
        list->addWidget(new QLabel(T("Перетащите PNG или добавьте изображение","Drop PNG files here or add an image")));
    for(size_t n=0;n<model().layers.size();++n){
        const auto &l=model().layers[n];if(qs(l.id)!=primary)continue;auto *card=cardBody(list,"layer/"+qs(l.id),qs(l.name),l.image);auto *box=new QVBoxLayout(card);
        auto *row=new QHBoxLayout;box->addLayout(row);
        if(!allLayerMarks&&!l.allows(level().db))button(T("Разрешить метку во всех состояниях","Allow marker in all states"),box,[this,n]{
            model().layers[n].markers.insert(level().db);markDirty();refreshMarks();
        });
        auto *name=new QLineEdit(qs(l.name));name->setMaxLength(100);row->addWidget(name,1);
        connect(name,&QLineEdit::editingFinished,this,[this,n,name]{
            auto v=name->text().trimmed();if(v.isEmpty()||v==qs(model().layers[n].name)){name->setText(qs(model().layers[n].name));return;}
            model().layers[n].name=v.toStdString();markDirty();refreshLayers();
        });
        auto *enabled=new QCheckBox(T("Сразу включён","Initially visible"));enabled->setChecked(l.enabled);row->addWidget(enabled);
        connect(enabled,&QCheckBox::toggled,this,[this,n](bool v){model().layers[n].enabled=v;markDirty();});
        auto *media=new QHBoxLayout;box->addLayout(media);
        button("PNG / GIF",media,[this,n]{
            std::string image;Animation clip;if(!importMedia(this,store,model(),selectMedia(this),image,clip))return;
            auto &l=model().layers[n];l.image=std::move(image);l.animation=std::move(clip);refreshLayers();markDirty();
        });
        auto *placementBody=cardBody(box,"layerPlacement/"+qs(l.id),T("Положение и привязки","Placement and attachments"),{});
        auto *placementLayout=new QVBoxLayout(placementBody);placementLayout->setContentsMargins(4,4,4,4);
        auto *behind=new QCheckBox(T("Позади модели","Behind avatar"));behind->setChecked(l.behind);placementLayout->addWidget(behind);
        connect(behind,&QCheckBox::toggled,this,[this,n](bool v){model().layers[n].behind=v;markDirty();});
        auto *form=new QFormLayout;placementLayout->addLayout(form);
        auto *parentBox=new ScrollSafe<QComboBox>;parentBox->setEnabled(!l.locked);parentBox->addItem(T("Без прикрепления","Not attached"),QString());
        for(const auto &candidate:model().layers){
            std::set<std::string> seen{l.id};auto *ancestor=&candidate;
            while(ancestor&&seen.insert(ancestor->id).second){
                auto it=std::find_if(model().layers.begin(),model().layers.end(),[&](const Layer &p){return p.id==ancestor->parent;});
                ancestor=it==model().layers.end()?nullptr:&*it;
            }
            if(!ancestor)parentBox->addItem(qs(candidate.name),qs(candidate.id));
        }
        parentBox->setCurrentIndex(std::max(0,parentBox->findData(qs(l.parent))));
        form->addRow(T("Прикрепить к","Attach to"),parentBox);
        connect(parentBox,&QComboBox::activated,this,[this,n,parentBox](int){model().layers[n].parent=parentBox->currentData().toString().toStdString();refreshLayers();markDirty();});
        auto field=[&](const QString &label,double value,double lo,double hi,double step,double factor,double Layer::*member,const QString &suffix){
            auto *w=number(value*factor,lo,hi,step,1,suffix);w->setEnabled(!l.locked);form->addRow(label,w);
            connect(w,&QDoubleSpinBox::valueChanged,this,[this,n,member,factor](double v){model().layers[n].*member=v/factor;markDirty();});
        };
        field(T("Точка вращения X","Pivot X from centre"),l.pivotX,-8192,8192,1,1,&Layer::pivotX," px");
        field(T("Точка вращения Y","Pivot Y from bottom"),l.pivotY,-8192,8192,1,1,&Layer::pivotY," px");
        button(T("Переместить на холсте","Move on canvas"),placementLayout,[this,n]{localPose=true;dragLayer=int(n);preview->setCursor(Qt::SizeAllCursor);preview->setFocus();})->setEnabled(!l.locked);
        button(T("Показать отдельно","Solo"),placementLayout,[this,n]{
            auto &id=model().layers[n].id;revealLayer.clear();
            preview->solo=preview->solo==id?std::string{}:id;updatePreview();preview->update();
        });
        auto *reveal=new QCheckBox(T("Показать скрытый объект на холсте","Reveal hidden object on canvas"));
        reveal->setObjectName("revealObject");reveal->setChecked(revealLayer==l.id);placementLayout->addWidget(reveal);
        connect(reveal,&QCheckBox::toggled,this,[this,n](bool on){preview->solo.clear();revealLayer=on?model().layers[n].id:std::string{};updatePreview();preview->update();});
        auto *lock=new QCheckBox(T("Закрепить положение","Lock placement"));placementLayout->addWidget(lock);lock->setChecked(l.locked);
        connect(lock,&QCheckBox::toggled,this,[this,n](bool on){model().layers[n].locked=on;markDirty();refreshLayers();});
        auto *inherit=new QCheckBox(T("Двигаться вместе со скрытым объектом","Follow hidden attachment"));
        placementLayout->addWidget(inherit);inherit->setChecked(l.followHidden);inherit->setEnabled(!l.locked);
        connect(inherit,&QCheckBox::toggled,this,[this,n](bool on){model().layers[n].followHidden=on;markDirty();});
        button(T("Привязки к вариантам…","Variant anchors…"),placementLayout,[this,n]{
            anchorDialog(n);
        })->setEnabled(!l.locked&&draft.layers.size()>1);
        auto *activationBody=cardBody(box,"layerActivation/"+qs(l.id),T("Условия активации","Activation conditions"),{});
        auto *activationForm=new QFormLayout(activationBody);activationForm->setContentsMargins(4,4,4,4);
        auto *quickAccess=new QCheckBox(T("Показывать в быстрых действиях","Show in quick actions"));
        quickAccess->setObjectName("quickAccess_"+qs(l.id));quickAccess->setChecked(l.quickAccess);
        quickAccess->setToolTip(T("Отдельная кнопка в док-панели и предпросмотре. Не изменяет начальную видимость, состав образов или условия активации.",
            "Add a separate button in the dock and preview. Does not change initial visibility, look composition or activation conditions."));
        activationForm->addRow(quickAccess);
        connect(quickAccess,&QCheckBox::toggled,this,[this,n](bool on){model().layers[n].quickAccess=on;markDirty(false);});
        auto *trigger=new ScrollSafe<QComboBox>;
        trigger->addItems({T("Вручную","Manual"),T("По эмоции","By emotion"),T("По громкости","By volume"),T("Эмоция и громкость","Emotion and volume")});
        trigger->setCurrentIndex(int(l.trigger));activationForm->addRow(helpLabel(T("Активация","Activation"),T("Автоматический слой включается по условию. Ручное переключение в быстрых действиях или горячими клавишами переопределяет условие до его следующего изменения; удержание временно показывает слой.","Automatic layers follow their condition. Manual toggle in quick actions or via hotkeys overrides it until the condition next changes; hold temporarily shows the layer.")),trigger);
        auto *emotion=new ScrollSafe<QComboBox>;emotion->addItem(T("Основная модель","Base model"),QString());
        for(const auto &e:model().submodels)emotion->addItem(qs(e.name),qs(e.id));
        int emotionIndex=emotion->findData(qs(l.emotionId));
        if(emotionIndex<0){emotion->addItem(T("Эмоция отсутствует","Emotion unavailable"),qs(l.emotionId));emotionIndex=emotion->count()-1;}
        emotion->setCurrentIndex(emotionIndex);activationForm->addRow(T("Эмоция","Emotion"),emotion);
        auto *minimum=new ScrollSafe<QSpinBox>,*maximum=new ScrollSafe<QSpinBox>;
        for(auto *w:{minimum,maximum}){w->setRange(-60,0);w->setSuffix(T(" дБ"," dB"));w->setKeyboardTracking(false);}
        minimum->setValue(l.minDb);maximum->setValue(l.maxDb);
        activationForm->addRow(helpLabel(T("Метка от","Marker from"),T("Диапазон активной метки, а не мгновенного сигнала. -60 дБ означает молчание.","Range of the active marker, not instantaneous audio. -60 dB is silence.")),minimum);
        activationForm->addRow(T("Метка до","Marker to"),maximum);
        auto updateControls=[enabled,emotion,minimum,maximum,activationForm](int mode){
            enabled->setVisible(mode==0);activationForm->setRowVisible(emotion,mode==1||mode==3);
            activationForm->setRowVisible(minimum,mode>=2);activationForm->setRowVisible(maximum,mode>=2);
        };
        updateControls(int(l.trigger));
        connect(trigger,qOverload<int>(&QComboBox::currentIndexChanged),this,[this,n,updateControls](int mode){
            if(mode<0)return;model().layers[n].trigger=LayerTrigger(mode);updateControls(mode);markDirty();
        });
        connect(emotion,qOverload<int>(&QComboBox::currentIndexChanged),this,[this,n,emotion](int i){if(i>=0){model().layers[n].emotionId=emotion->itemData(i).toString().toStdString();markDirty();}});
        connect(minimum,qOverload<int>(&QSpinBox::valueChanged),this,[this,n,maximum](int db){
            auto &layer=model().layers[n];layer.minDb=db;layer.maxDb=std::max(db,layer.maxDb);
            {QSignalBlocker block(maximum);maximum->setValue(layer.maxDb);}markDirty();
        });
        connect(maximum,qOverload<int>(&QSpinBox::valueChanged),this,[this,n,minimum](int db){
            auto &layer=model().layers[n];layer.maxDb=db;layer.minDb=std::min(db,layer.minDb);
            {QSignalBlocker block(minimum);minimum->setValue(layer.minDb);}markDirty();
        });
        layerOptions(box,n);
        auto *extra=new QHBoxLayout;box->addLayout(extra);
        auto duplicate=[this,n]{auto copy=model().layers[n];copy.id=QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
            copy.name+=T(" (копия)"," (copy)").toStdString();model().layers.push_back(std::move(copy));refreshLayers();markDirty();};
        auto change=[this,n]{auto &v=model().layers[n];v.part=!v.part;refreshLayers();markDirty();};
        auto convert=l.part?T("В аксессуары","To accessories"):T("В части модели","To model parts");
        button(T("Копия","Duplicate"),extra,duplicate);button(convert,extra,change);
        card->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(card,&QWidget::customContextMenuRequested,this,[card,duplicate,convert,change](QPoint p){
            QMenu menu;auto *copy=menu.addAction(T("Копия","Duplicate"));auto *move=menu.addAction(convert);
            auto *action=menu.exec(card->mapToGlobal(p));if(action==copy)duplicate();else if(action==move)change();
        });

    }
    list->addStretch();
    layerPanel->show();
}
QWidget *Window::createEmotionDock(){
    auto *dock=new EmotionDock;quickDock=dock;
    auto *root=new QVBoxLayout(dock);root->setContentsMargins(4,4,4,4);root->setSpacing(4);
    target=new ScrollSafe<QComboBox>;target->setObjectName("dockTarget");target->addItem(T("Все источники","All sources"),QString());target->setToolTip(T("Выберите, каким источником управлять в эфире. Все источники — команды для всех PNG-Mizer источников.","Choose the live source to control. All sources sends commands to all PNG-Mizer sources."));root->addWidget(target);
    connect(target,&QComboBox::currentIndexChanged,this,[this]{updateTarget();});
    button(T("Сброс эмоции","Reset emotion"),root,[this]{engine.clearEmotion();for(auto &t:outputs.snapshot(true))t.player->clearEmotion();})->setToolTip(T("Вернуть выбранные источники к основной модели в эфире.","Return the selected live sources to their base model."));
    auto *signal=new QLabel;root->addWidget(signal);
    connect(&dock->timer,&QTimer::timeout,this,[this,signal]{
        int db=-60;for(auto &t:outputs.snapshot(true))db=std::max(db,t.player->signalDb.load());
        signal->setText(T("Сигнал  ","Signal  ")+QString::number(db)+" dB");
    });
    auto *bar=new QHBoxLayout;root->addLayout(bar);
    auto *scroll=new QScrollArea;scroll->setWidgetResizable(true);root->addWidget(scroll);
    auto *body=new QWidget;scroll->setWidget(body);auto *contents=new QVBoxLayout(body);contents->setContentsMargins(4,4,4,4);
    auto block=[&](QString title,QString key,QVBoxLayout *&layout){
        auto *group=new QGroupBox(title);contents->addWidget(group);layout=new QVBoxLayout(group);layout->setContentsMargins(6,6,6,6);layout->setSpacing(3);
        auto *toggle=new QPushButton(title);toggle->setCheckable(true);toggle->setChecked(store.dockBlockVisible(key));toggle->setToolTip(T("Показать или скрыть этот раздел док-панели.","Show or hide this dock section."));bar->addWidget(toggle);
        group->setVisible(toggle->isChecked());
        connect(toggle,&QPushButton::toggled,group,[this,group,key](bool on){group->setVisible(on);store.saveDockBlock(key,on);});
    };
    block(T("Эмоции","Emotions"),"dockEmotions",quickLayout);
    block(T("Анимации","Animations"),"dockIdle",quickIdleLayout);block(T("Аксессуары и образы","Accessories & looks"),"dockLayers",quickLayerLayout);contents->addStretch();
    refreshEmotionDock();
    // Только ID активной эмоции 5 раз/с; список IDLE обновляем при изменении, без предпросмотра.
    connect(&dock->timer,&QTimer::timeout,this,[this]{
        const auto active=dockPlayer().activeEmotion();
        for(auto &[id,b]:quickButtons)if(b->isChecked()!=(id==active)){QSignalBlocker guard(b);b->setChecked(id==active);}
        if(active!=quickEmotionId)refreshQuickIdle();
        if(!quickLayerButtons.empty()){
            const auto layers=dockPlayer().activeLayers();
            for(auto &[id,b]:quickLayerButtons)if(b->isChecked()!=bool(layers.count(id))){QSignalBlocker guard(b);b->setChecked(layers.count(id)!=0);}
        }
    });
    return dock;
}
void Window::refreshEmotionDock(){
    if(!quickDock)return;
    quickButtons.clear();
    while(auto *item=quickLayout->takeAt(0)){delete item->widget();delete item;}
    if(dockModel().submodels.empty())quickLayout->addWidget(new QLabel(T("Нет эмоций","No emotions")));
    const auto active=dockPlayer().activeEmotion();
    for(const auto &emotion:dockModel().submodels){
        auto *b=new QPushButton(qs(emotion.name));b->setCheckable(true);b->setChecked(emotion.id==active);b->setToolTip(T("Переключить эмоцию в выбранных источниках OBS.","Switch expression in the selected OBS sources."));quickLayout->addWidget(b);
        quickButtons.emplace(emotion.id,b);
        connect(b,&QPushButton::clicked,this,[this,modelId=dockModel().id,id=emotion.id,name=emotion.name]{
            engine.triggerEmotion(modelId,id);
            for(auto &t:outputs.snapshot(true)){
                if(t.model==modelId)t.player->triggerEmotion(modelId,id);
                else for(const auto &m:models)if(m.id==t.model)
                    for(const auto &e:m.submodels)if(e.name==name){t.player->triggerEmotion(m.id,e.id);break;}
            }
            refreshQuickIdle();
        });
    }
    quickLayerButtons.clear();
    while(auto *item=quickLayerLayout->takeAt(0)){delete item->widget();delete item;}
    const auto &m=dockModel();
    auto heading=[&](QString text){
        auto *label=new QLabel(text);label->setTextFormat(Qt::PlainText);label->setWordWrap(true);
        QFont font=label->font();font.setBold(true);label->setFont(font);quickLayerLayout->addWidget(label);
    };
    if(!m.looks.empty())heading(T("Образы","Looks"));
    for(auto &[name,ids]:m.looks){
        auto *b=button(qs(name),quickLayerLayout,[this,modelId=dockModel().id,ids=ids]{
            preview->previous=preview->data;
            engine.wear(modelId,ids);
            for(auto &t:outputs.snapshot(true))if(t.model==modelId)t.player->wear(modelId,ids);
        });
        b->setObjectName("dockLook");b->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        b->setToolTip(qs(name)+"\n"+T("Применить сохранённый образ в выбранных источниках OBS.","Apply the saved look in the selected OBS sources."));
    }
    const auto layers=dockPlayer().activeLayers();
    const bool hasItems=std::any_of(m.layers.begin(),m.layers.end(),[](const Layer &l){return l.quickAccess;});
    if(hasItems)heading(T("Аксессуары","Accessories"));
    if(m.looks.empty()&&!hasItems){
        auto *empty=new QLabel(T("Нет образов или аксессуаров для быстрого переключения.","No looks or accessories for quick switching."));
        empty->setWordWrap(true);empty->setObjectName("dockEmptyLooks");quickLayerLayout->addWidget(empty);
    }
    for(const auto &l:m.layers){
        if(!l.quickAccess)continue;
        auto *b=new QPushButton(qs(l.name));b->setObjectName("dockQuickObject");b->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        b->setCheckable(true);b->setChecked(layers.count(l.id)!=0);
        b->setToolTip(qs(l.name)+"\n"+T("Переключить видимость предмета в выбранных источниках OBS.","Toggle the item's visibility in the selected OBS sources."));quickLayerLayout->addWidget(b);quickLayerButtons.emplace(l.id,b);
        connect(b,&QPushButton::clicked,this,[this,modelId=dockModel().id,id=l.id,name=l.name]{
            preview->previous=preview->data;engine.toggleLayer(modelId,id);
            for(auto &t:outputs.snapshot(true)){
                if(t.model==modelId)t.player->toggleLayer(modelId,id);
                else for(const auto &m:models)if(m.id==t.model)
                    for(const auto &layer:(m.id==draft.id?draft:m).layers)if(layer.quickAccess&&layer.name==name){t.player->toggleLayer(m.id,layer.id);break;}
            }
        });
    }
    refreshQuickIdle(true);
}
void Window::refreshQuickIdle(bool force){
    if(!quickDock)return;
    const auto active=dockPlayer().activeEmotion();
    const auto modelId=dockModel().id;
    if(!force&&quickModelId==modelId&&quickEmotionId==active)return;
    const auto p=resolveProfile(dockModel(),active);
    std::vector<std::tuple<int,size_t,std::string>> buttons;
    for(const auto &l:p.levels)for(size_t n=0;n<l.idle.size();++n){
        const auto &i=l.idle[n];if(i.button&&!i.name.empty()&&(!i.image.empty()||!i.animation.empty()))buttons.emplace_back(l.db,n,i.name);
    }
    if(quickModelId==modelId&&quickEmotionId==active&&quickIdleSignature==buttons)return;
    quickModelId=modelId;quickEmotionId=active;quickIdleSignature=buttons;
    while(auto *item=quickIdleLayout->takeAt(0)){if(auto *w=item->widget()){w->hide();w->deleteLater();}delete item;}
    if(buttons.empty())quickIdleLayout->addWidget(new QLabel(T("Назовите анимацию в редакторе","Name an idle in the editor")));
    for(const auto &[db,index,name]:buttons){
        auto *b=new QPushButton(qs(name));quickIdleLayout->addWidget(b);
        b->setToolTip(QString(T("Метка %1 дБ · проиграть один раз","Marker %1 dB · play once")).arg(db));
        connect(b,&QPushButton::clicked,this,[this,modelId,active,db,index,name]{engine.triggerIdle(modelId,active,db,index,name);
            for(auto &t:outputs.snapshot(true)){
                const auto emotion=t.player->activeEmotion();
                if(t.model==modelId&&emotion==active)t.player->triggerIdle(modelId,active,db,index,name);
                else for(const auto &m:models)if(m.id==t.model){
                    const auto profile=resolveProfile(m,emotion);
                    for(const auto &l:profile.levels)if(l.db==db)
                        for(size_t n=0;n<l.idle.size();++n)if(l.idle[n].name==name){t.player->triggerIdle(m.id,emotion,db,n,name);break;}
                }
            }
        });
    }
}
void Window::refreshEmotions(){
    emotionActions->setEnabled(sub()!=nullptr);
    clearLegacy->setVisible(sub()&&!sub()->defaultImage.empty());
}
void Window::updatePreview(){
    const auto next=engine.preview(preview->solo.empty()?revealLayer:preview->solo);
    const auto &old=preview->data;
    const bool layersChanged=next.layers.size()!=old.layers.size()||!std::equal(next.layers.begin(),next.layers.end(),old.layers.begin(),[](const auto &a,const auto &b){
        return a.id==b.id&&a.image.cacheKey()==b.image.cacheKey()&&a.x==b.x&&a.y==b.y&&a.scale==b.scale&&a.angle==b.angle&&a.behind==b.behind&&a.shake==b.shake&&a.breath==b.breath&&a.sway==b.sway;
    });
    const bool changed=layersChanged||next.image.cacheKey()!=old.image.cacheKey()||next.width!=old.width||next.height!=old.height||
        next.frame.scale!=old.frame.scale||next.frame.dx!=old.frame.dx||next.frame.dy!=old.frame.dy||next.frame.angle!=old.frame.angle;
    preview->data=next;
    if(preview->isVisible()&&changed)preview->update();
    const int newLevel=(sub()?sub()->id:std::string{})==next.frame.emotionId?int(next.frame.level):-1;
    const bool meterChanged=int(meter->db)!=int(next.frame.db)||meter->level!=newLevel;
    meter->db=next.frame.db;meter->level=newLevel;if(meter->isVisible()&&meterChanged)meter->update();
    const auto &p=preview->data;
    const double memory=engine.textureBytes.load()/1e6;
    const auto text=QString(T("%1 дБ · %2×%3 · %4 PNG / %5 MB%6","%1 dB · %2×%3 · %4 PNG / %5 MB%6")).arg(meter->db,0,'f',1).arg(p.width).arg(p.height)
        .arg(qulonglong(p.textures)).arg(memory,0,'f',1).arg(p.loading?T("\nЗагрузка модели…","\nLoading model…"):QString());
    if(status->text()!=text)status->setText(text);
    if(mode==0){inspector->setEnabled(!p.loading);syncTestButtons();}
}
}

