// SPDX-License-Identifier: GPL-2.0-or-later
#include "window.hpp"
#include "help.hpp"
#include "animation_dialog.hpp"
#include "i18n.hpp"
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
namespace mizer {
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
    w->setToolTip(inherited?T("Значение от родительской модели","Value from parent model"):QString());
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
    explicit InstantHelp(const QString &tip):QLabel("?"),text(tip){
        setFixedSize(17,17);setAlignment(Qt::AlignCenter);setCursor(Qt::WhatsThisCursor);
        setStyleSheet("background:#353a45;color:#d5dbe4;border-radius:8px;font-weight:bold;");
        setAccessibleDescription(tip);
    }
protected:
    void enterEvent(QEnterEvent *event)override{
        QLabel::enterEvent(event);
        if(!popup){
            popup=new QLabel(text,this,Qt::ToolTip|Qt::FramelessWindowHint);
            popup->setAttribute(Qt::WA_ShowWithoutActivating);popup->setAttribute(Qt::WA_TransparentForMouseEvents);
            popup->setTextFormat(Qt::PlainText);popup->setWordWrap(true);
            popup->setStyleSheet("QLabel{background:#30343b;color:#e5e7eb;padding:8px;border:1px solid #646c79;border-radius:4px;font-weight:normal;}");
            popup->setFixedWidth(320);popup->setFixedHeight(popup->heightForWidth(320));
        }
        auto pos=mapToGlobal(QPoint(width()+6,height()+4));
        if(auto *screen=QGuiApplication::screenAt(mapToGlobal(rect().center()))){
            const auto bounds=screen->availableGeometry();
            pos.setX(std::max(bounds.left(),std::min(pos.x(),bounds.right()-popup->width()+1)));
            if(pos.y()+popup->height()>bounds.bottom())pos.setY(std::max(bounds.top(),mapToGlobal(QPoint(0,0)).y()-popup->height()-4));
        }
        popup->move(pos);popup->show();
    }
    void leaveEvent(QEvent *event)override{if(popup)popup->hide();QLabel::leaveEvent(event);}
    void hideEvent(QHideEvent *event)override{if(popup)popup->hide();QLabel::hideEvent(event);}
private:
    QString text;
    QLabel *popup=nullptr;
};
QLabel *question(const QString &tip){return new InstantHelp(tip);}
QWidget *helpLabel(const QString &text,const QString &tip){
    auto *w=new QWidget;auto *l=new QHBoxLayout(w);l->setContentsMargins(0,0,0,0);l->setSpacing(5);
    auto *label=new QLabel(text);label->setWordWrap(true);l->addWidget(label);l->addWidget(question(tip));l->addStretch();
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
    p.setBrush(QColor("#6ab78b"));p.drawRoundedRect(QRectF(20,22,std::max(0,pixel(int(db))-20),13),3,3);
    for(int i=0;i<int(marks.size());++i){
        int v=i==dragging?proposed:marks[size_t(i)],x=pixel(v);
        const bool collision=i==dragging&&std::any_of(marks.begin(),marks.end(),[&](int mark){return mark==proposed&&mark!=marks[size_t(i)];});
        QColor color=collision?QColor("#e57575"):i==selected?QColor("#e6b36b"):i==level?QColor("#75dba0"):inherited?QColor("#707b8b"):QColor("#a1a7b2");
        p.setPen(QPen(color,2));p.drawLine(x,12,x,45);p.setBrush(color);
        p.drawPolygon(QPolygonF{QPointF(x-5,45),QPointF(x+5,45),QPointF(x,51)});
        if(i==selected||marks.size()<9)p.drawText(QRect(x-22,52,44,18),Qt::AlignCenter,QString::number(v));
    }
    p.setPen(QColor("#a1a7b2"));p.drawText(QRect(0,68,width(),16),Qt::AlignCenter,inherited?T("Метки от родителя · редактируются мышью","Parent markers · editable"):T("−60 дБ   ·   Двойной щелчок: добавить   ·   0 дБ","−60 dB   ·   Double-click to add   ·   0 dB"));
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
void PreviewWidget::paintEvent(QPaintEvent*){
    QPainter p(this);p.fillRect(rect(),QColor("#15171b"));p.setRenderHint(QPainter::SmoothPixmapTransform);
    // Предпросмотр повторяет пропорции реального холста, включая прозрачные поля.
    const double ratio=std::min(double(width())/data.width,double(height())/data.height);
    const int w=std::max(1,int(std::round(data.width*ratio))),h=std::max(1,int(std::round(data.height*ratio)));
    const QRect r((width()-w)/2,(height()-h)/2,w,h);
    for(int y=r.top();y<r.bottom();y+=16)for(int x=r.left();x<r.right();x+=16)
        if(((x-r.left())/16+(y-r.top())/16)%2==0)p.fillRect(QRect(x,y,std::min(16,r.right()-x+1),std::min(16,r.bottom()-y+1)),QColor("#20232a"));
    if(data.image.isNull()&&data.layers.empty()){p.setPen(QColor("#9199a5"));p.drawText(rect(),Qt::AlignCenter,T("Добавьте основное PNG","Add a base PNG"));return;}
    p.save();p.setClipRect(r);auto motion=[&](bool shake,bool breath,bool sway){
        p.translate(r.center().x()+(shake?data.frame.dx*ratio:0),r.bottom()+(shake?data.frame.dy*ratio:0));
        if(sway)p.rotate(data.frame.angle);
        if(breath)p.scale(data.frame.scale,data.frame.scale);
    };
    auto layers=[&](bool behind){
        for(const auto &l:data.layers)if(l.behind==behind){
            p.save();motion(l.shake,l.breath,l.sway);p.translate(l.x*ratio,l.y*ratio);p.rotate(l.angle);p.scale(l.scale,l.scale);
            p.drawImage(QRectF(-w/2.,-h,w,h),l.image);p.restore();
        }
    };
    layers(true);p.save();motion(true,true,true);if(!data.image.isNull())p.drawImage(QRectF(-w/2.,-h,w,h),data.image);p.restore();layers(false);p.restore();
}
Window::Window(Engine &e,Store s,QWidget *parent):QWidget(parent),engine(e),store(std::move(s)),hotkeys(e){
    setWindowTitle("OBS-PNG-Mizer  ·  1.2.0");resize(600,720);setMinimumSize(360,300);
    // Статическая палитра и небольшие отступы, без теней, эффектов и анимации UI.
    setStyleSheet(R"(QDialog,QWidget{background:#202328;color:#e5e7eb;}
        QLineEdit,QComboBox,QSpinBox,QDoubleSpinBox,QPushButton{background:#2e333b;border:1px solid #444b56;border-radius:5px;padding:3px 6px;}
        QPushButton:hover{background:#3c444f;} QPushButton:checked{background:#39594a;border-color:#6ab78b;}
        QPushButton:disabled{color:#727985;} QGroupBox{border:1px solid #393f49;border-radius:6px;margin-top:9px;padding-top:7px;}
        QGroupBox::title{subcontrol-origin:margin;left:8px;padding:0 3px;}
        QTabBar::tab{padding:6px 12px;background:#2c3036;border-top-left-radius:4px;border-top-right-radius:4px;}
        QTabBar::tab:selected{background:#414650;} QScrollArea{border:none;} QTabWidget::pane{border:1px solid #393f49;})");
    auto *root=new QVBoxLayout(this);root->setContentsMargins(8,8,8,8);root->setSpacing(4);
    auto *top=new QHBoxLayout;root->addLayout(top);
    top->addWidget(new QLabel(T("Модель","Model")));modelBox=new ScrollSafe<QComboBox>;top->addWidget(modelBox,1);
    top->addWidget(question(T("Переключение модели меняет все PNG и индивидуальные настройки громкости. Источник в OBS остаётся прежним.","Switching models changes all PNGs and model-specific voice settings. The OBS source stays the same.")));
    saveButton=button(T("Сохранить","Save"),top,[this]{commitDraft();});saveButton->setEnabled(true);
    saveButton->setToolTip(T("Сохранить изменения модели. Аудиоисточник и параметры громкости действуют сразу до сохранения или отмены.","Save model changes. Audio source and voice tuning apply live until saved or discarded."));
    previewToggle=new QCheckBox(T("Предпросмотр","Preview"));previewToggle->setChecked(true);root->addWidget(previewToggle);
    preview=new PreviewWidget;preview->setMinimumHeight(104);preview->setMaximumHeight(156);root->addWidget(preview);
    status=new QLabel;status->setWordWrap(true);root->addWidget(status);
    pages=new EditorTabs;root->addWidget(pages,1);
    auto *settingsScroll=new QScrollArea;settingsScroll->setWidgetResizable(true);pages->addTab(settingsScroll,T("Настройки","Settings"));
    auto *settingsBody=new QWidget;auto *settings=new QVBoxLayout(settingsBody);settings->setContentsMargins(6,6,6,6);settings->setSpacing(4);settingsScroll->setWidget(settingsBody);
    auto *generalScroll=new QScrollArea;generalScroll->setWidgetResizable(true);
    auto *generalBody=new QWidget;auto *general=new QVBoxLayout(generalBody);general->setContentsMargins(6,6,6,6);general->setSpacing(4);generalScroll->setWidget(generalBody);
    auto *languageRow=new QHBoxLayout;general->addLayout(languageRow);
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
    auto *actions=new QGridLayout;general->addLayout(actions);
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
    general->addWidget(helpLabel(T("Аудиоисточник OBS","OBS audio source"),T("Выберите источник OBS. Он применяется сразу; Сохранить закрепляет изменение, Отмена возвращает предыдущий источник.","Choose an OBS source. Applies immediately; Save persists the change, Discard restores the previous source.")));
    audioBox=new ScrollSafe<QComboBox>;general->addWidget(audioBox);
    general->addWidget(helpLabel(T("Аудиоисточник по умолчанию","Default audio source"),T("Общая настройка плагина. Применяется при создании и импорте новых моделей; текущие модели не меняются. Можно выбрать другой источник в каждой модели.","Global plugin setting. Used when creating and importing models; existing models are unchanged. Each model can select a different source.")));
    defaultAudioBox=new ScrollSafe<QComboBox>;general->addWidget(defaultAudioBox);
    connect(defaultAudioBox,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int i){
        if(i>=0&&!store.saveDefaultAudio(defaultAudioBox->itemData(i).toString().toStdString())){
            QMessageBox::warning(this,T("Ошибка","Error"),T("Не удалось сохранить источник по умолчанию.","Could not save the default source."));refreshAudio();
        }
    });
    general->addWidget(helpLabel(T("Интервал смены вариаций (общий)","Voice variation interval (global)"),T("Если на активной метке несколько PNG, они сменяются случайно без повторов до завершения цикла. Интервал для моделей без своего таймера и сохраняется сразу.","When an active marker has multiple PNGs, they rotate in shuffled cycles without repeats. Models can override the interval. Saved immediately.")));
    auto *variationMs=new ScrollSafe<QSpinBox>;variationMs->setRange(minVariationMs,maxVariationMs);
    variationMs->setSuffix(T(" мс"," ms"));variationMs->setSingleStep(10);variationMs->setKeyboardTracking(false);
    variationMs->setValue(store.variationMs());engine.setVariationMs(variationMs->value());general->addWidget(variationMs);
    connect(variationMs,qOverload<int>(&QSpinBox::valueChanged),this,[this,variationMs](int ms){
        if(store.saveVariationMs(ms))engine.setVariationMs(ms);
        else{QSignalBlocker guard(variationMs);variationMs->setValue(store.variationMs());
            QMessageBox::warning(this,T("Ошибка","Error"),T("Не удалось сохранить интервал.","Could not save the interval."));}
    });
    auto *entry=new QCheckBox(T("Общий режим: только при смене метки","Global: change only on marker entry"));
    entry->setChecked(store.onEntry());engine.setOnEntry(entry->isChecked());general->addWidget(entry);
    connect(entry,&QCheckBox::toggled,this,[this,entry](bool on){
        if(store.saveOnEntry(on))engine.setOnEntry(on);
        else{QSignalBlocker guard(entry);entry->setChecked(!on);
            QMessageBox::warning(this,"PNG-Mizer",T("Не удалось сохранить режим.","Could not save mode."));}
    });
    general->addWidget(helpLabel(T("Вариации этой модели","Model variations"),T("При смене метки вариант выбирается один раз до следующего перехода. Сохраните модель для экспорта настроек.","On entry, pick one variant until the next marker. Save the model to export its settings.")));
    modelMode=new ScrollSafe<QComboBox>;
    modelMode->addItems({T("Общий режим","Use global mode"),T("По таймеру","Timer"),T("При смене метки","On marker entry")});
    general->addWidget(modelMode);
    customMs=new QCheckBox(T("Свой интервал таймера","Custom timer interval"));general->addWidget(customMs);
    modelMs=new ScrollSafe<QSpinBox>;modelMs->setRange(minVariationMs,maxVariationMs);modelMs->setSingleStep(10);
    modelMs->setSuffix(T(" мс"," ms"));modelMs->setKeyboardTracking(false);general->addWidget(modelMs);
    connect(modelMode,&QComboBox::currentIndexChanged,this,[this](int i){draft.variationMode=i-1;markDirty();});
    connect(customMs,&QCheckBox::toggled,this,[this](bool on){
        modelMs->setEnabled(on);draft.variationMs=on?modelMs->value():0;markDirty();
    });
    connect(modelMs,&QSpinBox::valueChanged,this,[this](int ms){if(customMs->isChecked()){draft.variationMs=ms;markDirty();}});
    connect(variationMs,&QSpinBox::valueChanged,this,[this](int ms){if(!customMs->isChecked())modelMs->setValue(ms);});
    button(T("Обновить аудиоисточники","Refresh audio sources"),general,[this]{refreshAudio();engine.reconnectAudio();});
    button(T("Открыть папку модели","Open model folder"),general,[this]{QDesktopServices::openUrl(QUrl::fromLocalFile(store.directory(model())));});
    general->addStretch();
    settings->addWidget(helpLabel(T("Редактировать состояние","Edit state"),T("Выбор редактора не переключает модель в эфире. Эмоции активируются на отдельной вкладке или горячими клавишами.","Selecting the editor does not switch the live model. Activate emotions in their tab or by hotkey.")));
    editBox=new ScrollSafe<QComboBox>;settings->addWidget(editBox);
    connect(editBox,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int i){if(i>=0)selectEditor(i-1);});
    settings->addWidget(helpLabel(T("Шкала громкости","Voice level"),T("Слева тишина −60 дБ, справа максимальный сигнал 0 дБ. Активируется самый высокий достигнутый порог. Двойной щелчок добавляет метку; зажмите и перетащите её.","Silence is −60 dB on the left, maximum signal is 0 dB on the right. The highest crossed threshold becomes active. Double-click to add a marker; drag to move it.")));
    meter=new MeterWidget;settings->addWidget(meter);
    auto *thresholdRow=new QHBoxLayout;settings->addLayout(thresholdRow);
    thresholdRow->addWidget(helpLabel(T("Порог выбранной метки","Selected threshold"),T("Введите точное значение от −59 до 0 дБ. Метки могут менять порядок; −60 дБ закреплена, повторяющиеся значения запрещены.","Enter an exact value from −59 to 0 dB. Markers can change order; −60 dB is fixed and duplicates are not allowed.")),1);
    thresholdBox=new ScrollSafe<QSpinBox>;thresholdBox->setRange(-60,0);thresholdBox->setSuffix(T(" дБ"," dB"));thresholdBox->setKeyboardTracking(false);thresholdRow->addWidget(thresholdBox);
    applyThreshold=button(T("Применить","Apply"),thresholdRow,[this]{
        if(!moveLevel(mark,thresholdBox->value())){
            QMessageBox::warning(this,T("Порог","Threshold"),T("Порог занят или недоступен. Выберите свободное значение от −59 до 0 дБ.","Threshold is occupied or unavailable. Choose an unused value from −59 to 0 dB."));
            refreshMarks();
        }
    });
    auto *bar=new QHBoxLayout;settings->addLayout(bar);
    button(T("+ Метка","+ Marker"),bar,[this]{addLevel(int(meter->db));});button(T("Удалить метку","Delete marker"),bar,[this]{removeLevel();});
    resetMarkers=button(T("Вернуть метки родителя","Reset to parent markers"),settings,[this]{
        if(!sub()||sub()->inheritMarkers)return;
        if(QMessageBox::question(this,T("Метки","Markers"),T("Вернуть метки родителя? PNG и IDLE на несовпадающих порогах будут убраны из эмоции.","Restore parent markers? PNG and idle overrides at unmatched thresholds will be removed from this emotion."))!=QMessageBox::Yes)return;
        sub()->inheritMarkers=true;syncMarkers(model(),*sub());mark=0;refreshMarks();refreshEditor();markDirty();
    });
    auto *body=new QWidget;editorLayout=new QVBoxLayout(body);editorLayout->setContentsMargins(0,0,0,0);settings->addWidget(body);settings->addStretch();
    auto *emotionScroll=new QScrollArea;emotionScroll->setWidgetResizable(true);pages->addTab(emotionScroll,T("Эмоции","Emotions"));
    auto *emotionBody=new QWidget;emotionLayout=new QVBoxLayout(emotionBody);emotionScroll->setWidget(emotionBody);
    button(T("+ Эмоция","+ Emotion"),emotionLayout,[this]{addEmotion();});
    button(T("Вернуться к основной","Return to base"),emotionLayout,[this]{engine.clearEmotion();});
    emotionLayout->addWidget(helpLabel(T("Горячие клавиши OBS","OBS hotkeys"),T("Откройте Настройки OBS → Горячие клавиши. В поиске введите PNG-Mizer. Сочетания сохраняет OBS в текущем профиле. Эмоции другой модели не активируются.","Open OBS Settings → Hotkeys and search for PNG-Mizer. OBS saves key bindings in the current profile. Emotions from another model cannot be activated.")));
    pages->addTab(generalScroll,T("Модель","Model"));
    auto *layerScroll=new QScrollArea;layerScroll->setWidgetResizable(true);pages->addTab(layerScroll,T("Слои","Layers"));
    auto *layerBody=new QWidget;layerLayout=new QVBoxLayout(layerBody);layerScroll->setWidget(layerBody);
    layerLayout->addWidget(helpLabel(T("Дополнительные слои","Additional layers"),T("Выберите, какие движения модели повторять. Включаются вручную, по эмоции, активной метке громкости или обоим условиям после сохранения. Управление через док и бинды остаётся.","Choose which avatar movements to follow. Activate manually, by emotion, by active voice marker, or both after saving. Dock and hotkey controls remain available.")));
    auto *layerActions=new QHBoxLayout;layerLayout->addLayout(layerActions);
    button(T("+ Слой PNG/GIF","+ PNG/GIF layer"),layerActions,[this]{addLayer(false);});
    button(T("+ Слой из кадров","+ Layer from frames"),layerActions,[this]{addLayer(true);});
    auto *faq=new QTextBrowser;faq->setOpenExternalLinks(true);faq->setHtml(QString::fromUtf8(englishUi?faqHtmlEn:faqHtml));pages->addTab(faq,"FAQ");
    connect(previewToggle,&QCheckBox::toggled,this,[this](bool on){preview->setVisible(on);updateActivity();});
    connect(pages,&QTabWidget::currentChanged,this,[this](int page){if(page==3&&!draft.id.empty())refreshLayers();updateActivity();});
    meter->selectMark=[this](int n){mark=n;refreshMarks();refreshEditor();};
    meter->addMark=[this](int n){addLevel(n);};meter->moveMark=[this](int n,int d){if(!moveLevel(n,d))refreshMarks();};
    connect(modelBox,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int i){if(i>=0)activate(i);});
    connect(audioBox,qOverload<int>(&QComboBox::currentIndexChanged),this,[this](int i){if(i>=0){model().audioUuid=audioBox->itemData(i).toString().toStdString();markDirty();}});
    models=store.loadAll();
    if(models.empty()){models.push_back(store.create(T("Новая модель","New model")));store.save(models.front());}
    const auto active=store.active();
    for(size_t i=0;i<models.size();++i)if(models[i].id==active)index=int(i);
    refreshModels();activate(index);
    uiTimer.setInterval(33);connect(&uiTimer,&QTimer::timeout,this,[this]{updatePreview();});
    reconnectTimer.setInterval(1000);connect(&reconnectTimer,&QTimer::timeout,this,[this]{engine.reconnectAudio();});reconnectTimer.start();
}
Window::~Window(){uiTimer.stop();reconnectTimer.stop();engine.previewOpen=false;}
void Window::showEvent(QShowEvent*e){QWidget::showEvent(e);refreshAudio();updateActivity();}
void Window::hideEvent(QHideEvent*e){QWidget::hideEvent(e);uiTimer.stop();engine.previewOpen=false;engine.reconnectAudio();}
void Window::closeEvent(QCloseEvent *e){
    if(resolveDirty())QWidget::closeEvent(e);else e->ignore();
}
void Window::updateActivity(){
    const bool full=isVisible()&&(previewToggle->isChecked()||pages->currentIndex()==0);
    const bool buttonsOnly=isVisible()&&!full&&pages->currentIndex()==1;
    engine.previewOpen=full;
    if(full||buttonsOnly){uiTimer.setInterval(full?(previewToggle->isChecked()?33:50):200);uiTimer.start();updatePreview();}else uiTimer.stop();
    engine.reconnectAudio();
}
void Window::refreshModels(){
    QSignalBlocker block(modelBox);modelBox->clear();
    for(auto &m:models)modelBox->addItem(qs(m.name));modelBox->setCurrentIndex(index);
}
void Window::refreshAudio(){
    QSignalBlocker block(audioBox),defaultBlock(defaultAudioBox);
    audioBox->clear();defaultAudioBox->clear();
    audioBox->addItem(T("Не выбран","None selected"),QString());defaultAudioBox->addItem(T("Не выбран","None selected"),QString());
    QSet<QString> seen;
    struct Data{QComboBox *box,*defaults;QSet<QString>*seen;};Data enumData{audioBox,defaultAudioBox,&seen};
    auto add=[](void *ptr,obs_source_t *s)->bool{
        auto &d=*static_cast<Data*>(ptr);
        if(!(obs_source_get_output_flags(s)&OBS_SOURCE_AUDIO))return true;
        const auto uuid=QString::fromUtf8(obs_source_get_uuid(s));
        if(!d.seen->contains(uuid)){d.seen->insert(uuid);const auto name=QString::fromUtf8(obs_source_get_name(s));d.box->addItem(name,uuid);d.defaults->addItem(name,uuid);}
        return true;
    };
    obs_enum_sources(add,&enumData);
    for(uint32_t i=0;i<MAX_CHANNELS;++i){auto *s=obs_get_output_source(i);if(s){add(&enumData,s);obs_source_release(s);}}
    auto select=[](QComboBox *box,const std::string &uuid){
        int idx=box->findData(qs(uuid));
        if(idx<0&&!uuid.empty()){box->addItem(T("Источник отсутствует","Source unavailable"),qs(uuid));idx=box->count()-1;}
        box->setCurrentIndex(std::max(0,idx));
    };
    select(audioBox,model().audioUuid);select(defaultAudioBox,store.defaultAudio());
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
void Window::refreshMarks(){
    meter->marks.clear();for(auto &l:profile().levels)meter->marks.push_back(l.db);
    meter->selected=mark;meter->editable=true;meter->inherited=sub()&&sub()->inheritMarkers;meter->update();
    inheritedStyle(thresholdBox,sub()&&sub()->inheritMarkers);
    resetMarkers->setVisible(sub()&&!sub()->inheritMarkers);
    const bool editable=mark>0&&meter->editable;
    thresholdBox->setEnabled(editable);applyThreshold->setEnabled(editable);
    thresholdBox->setRange(editable?-59:-60,0);thresholdBox->setValue(level().db);
}
void Window::markDirty(){
    if(draft.id.empty())return;
    if(editSub<0)for(auto &s:model().submodels)syncMarkers(model(),s);
    engine.applyAudioSettings(draft);
    dirty=!store.equivalent(draft,savedModel());
    saveButton->setText(dirty?T("Сохранить *","Save *"):T("Сохранить","Save"));
}
bool Window::commitDraft(){
    if(auto *focus=QApplication::focusWidget();focus&&isAncestorOf(focus)&&focus!=saveButton)focus->clearFocus();
    if(!dirty)return true;
    if(!store.save(draft)){
        QMessageBox::warning(this,T("Ошибка","Error"),T("Не удалось сохранить модель. Черновик оставлен без изменений.","Could not save model. Draft retained."));return false;
    }
    models[size_t(index)]=draft;dirty=false;markDirty();refreshModels();
    engine.setModel(savedModel(),store.directory(savedModel())+"/Images");
    hotkeys.sync(models);refreshEmotionDock();refreshEmotions();
    return true;
}
bool Window::resolveDirty(){
    if(auto *focus=QApplication::focusWidget();focus&&isAncestorOf(focus))focus->clearFocus();
    if(!dirty)return true;
    const auto choice=QMessageBox::question(this,T("Несохранённые изменения","Unsaved changes"),
        T("Сохранить изменения модели?","Save model changes?"),QMessageBox::Save|QMessageBox::Discard|QMessageBox::Cancel,QMessageBox::Save);
    if(choice==QMessageBox::Save)return commitDraft();
    if(choice==QMessageBox::Discard){loadDraft();return true;}
    return false;
}
void Window::loadDraft(){
    draft=savedModel();editSub=-1;mark=0;dirty=false;
    {QSignalBlocker a(modelMode),b(modelMs),c(customMs);
        modelMode->setCurrentIndex(draft.variationMode+1);customMs->setChecked(draft.variationMs!=0);
        modelMs->setEnabled(draft.variationMs!=0);modelMs->setValue(draft.variationMs?draft.variationMs:store.variationMs());}
    for(auto &s:draft.submodels)syncMarkers(draft,s);
    refreshModels();refreshAudio();refreshCanvas();refreshEditBox();refreshMarks();refreshEditor();refreshEmotions();refreshLayers();markDirty();
}
void Window::activate(int i){
    if(i<0||i>=int(models.size()))return;
    if(!draft.id.empty()&&!resolveDirty()){refreshModels();return;}
    index=i;loadDraft();
    if(!store.saveActive(savedModel().id))blog(LOG_WARNING,"[OBS-PNG-Mizer] Active model save failed");
    engine.setModel(savedModel(),store.directory(savedModel())+"/Images");hotkeys.sync(models);refreshEmotionDock();
}
void Window::refreshEditBox(){
    QSignalBlocker guard(editBox);editBox->clear();editBox->addItem(T("Основная модель","Base model"));
    for(const auto &s:model().submodels)editBox->addItem(qs(s.name));
    editBox->setCurrentIndex(editSub+1);
}
void Window::selectEditor(int i){
    if(i>=int(model().submodels.size())||i< -1)return;
    editSub=i;mark=0;
    if(auto *s=sub())syncMarkers(model(),*s);
    refreshEditBox();refreshMarks();refreshEditor();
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
    bool ok=false;auto name=QInputDialog::getText(this,T("Название","Name"),T("Название","Name"),QLineEdit::Normal,qs(model().name),&ok).trimmed();
    if(ok&&!name.isEmpty()){model().name=name.toStdString();refreshModels();markDirty();}
}
void Window::duplicateModel(){
    if(!resolveDirty())return;
    Model copy; if(store.duplicate(model(),copy,qs(model().name)+T(" — копия"," — copy"))){models.push_back(copy);activate(int(models.size())-1);}
    else QMessageBox::warning(this,T("Ошибка","Error"),T("Не удалось скопировать модель.","Could not duplicate the model."));
}
void Window::deleteModel(){
    if(!resolveDirty())return;
    if(QMessageBox::question(this,T("Удалить модель","Delete model"),T("Удалить модель и её локальные копии PNG?","Delete the model and its local PNG copies?"))!=QMessageBox::Yes)return;
    if(!store.remove(model())){QMessageBox::warning(this,T("Ошибка","Error"),T("Не удалось удалить папку.","Could not delete the folder."));return;}
    models.erase(models.begin()+index);draft={};dirty=false;
    if(models.empty()){models.push_back(store.create(T("Новая модель","New model")));store.save(models.front());}
    activate(std::min(index,int(models.size())-1));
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
    if(!shared)for(auto &layer:model().layers){layer.markers.erase(db);layer.poses.erase(db);}
    --mark;refreshMarks();refreshEditor();markDirty();
}
bool Window::moveLevel(int i,int db){
    if(i<0)return false;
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
        auto result=editAnimation(this,store,model(),{},{});if(!result)return;
        idle.animation=std::move(*result);idle.image=idle.animation.front().image;
    }else if(!importMedia(this,store,model(),selectMedia(this),idle.image,idle.animation))return;
    // Первый собственный IDLE заменяет список родителя.
    if(sub()&&!level().ownIdle){level().idle.clear();level().groupMin=3;level().groupMax=7;}
    level().ownIdle=true;level().idle.push_back(std::move(idle));refreshEditor();markDirty();
}
void Window::editIdleAnimation(size_t index,const Idle &shown){
    auto result=editAnimation(this,store,model(),shown.animation,shown.image);
    if(!result)return;ensureOwnIdle();auto &i=level().idle[index];
    i.animation=std::move(*result);i.image=i.animation.front().image;refreshEditor();markDirty();
}
void Window::ensureOwnIdle(){
    if(!sub()||level().ownIdle)return;
    const auto effective=resolveProfile(model(),sub()->id).levels[size_t(mark)];
    auto &l=level();l.idle=effective.idle;l.groupMin=effective.groupMin;l.groupMax=effective.groupMax;l.ownIdle=true;
}
void Window::refreshEditor(){
    const int previousTab=editorTabs?editorTabs->currentIndex():0;
    if(editor){
        // Старые поля не должны сохранять данные уже выбранной новой модели.
        for(auto *child:editor->findChildren<QObject*>())QObject::disconnect(child,nullptr,this,nullptr);
        editorLayout->removeWidget(editor);editor->hide();editor->deleteLater();
    }
    editor=new QWidget;editorLayout->addWidget(editor);auto *layout=new QVBoxLayout(editor);layout->setContentsMargins(0,0,0,0);layout->setSpacing(4);
    auto *tabs=new EditorTabs;editorTabs=tabs;layout->addWidget(tabs);
    auto *voice=new QWidget;auto *vl=new QVBoxLayout(voice);vl->setContentsMargins(6,6,6,6);vl->setSpacing(4);tabs->addTab(voice,T("Голос и IDLE","Voice and idle"));
    auto *caption=new QLabel(mark?QString(T("Порог %1 дБ","Threshold %1 dB")).arg(level().db):T("Молчание (базовое состояние)","Silence (base state)"));vl->addWidget(caption);
    const Level shown=sub()?resolveProfile(model(),sub()->id).levels[size_t(mark)]:level();
    const bool inheritedIdle=sub()&&!level().ownIdle&&sub()->defaultImage.empty();
    const bool inheritedBase=sub()&&level().image.empty()&&sub()->defaultImage.empty();
    auto *base=new QHBoxLayout;vl->addLayout(base);base->addWidget(thumbnail(store,model(),shown.image));
    auto *baseLabel=helpLabel(T("Основное PNG","Base PNG")+(inheritedBase?T(" · от родителя"," · parent"):QString()),T("Картинка отображается, пока активна эта метка и не воспроизводится IDLE.","This image is shown while the marker is active and idle is not playing."));
    inheritedStyle(baseLabel,inheritedBase);base->addWidget(baseLabel,1);button(T("PNG / GIF","PNG / GIF"),base,[this]{importBase();});
        auto *baseActions=new QHBoxLayout;vl->addLayout(baseActions);
    button(T("Редактор кадров","Frame editor"),baseActions,[this]{editBaseAnimation();});
    if(!shown.animation.empty())baseActions->addWidget(new QLabel(QString::number(shown.animation.size())+T(" кадр."," frames")));
    if(sub()&&!level().image.empty())button(T("Вернуть PNG родителя","Reset PNG to parent"),baseActions,[this]{level().image.clear();level().animation.clear();level().variations.clear();refreshEditor();markDirty();});
    auto *variationGroup=new QGroupBox(T("Вариации речи","Voice variations"));vl->addWidget(variationGroup);
    auto *variations=new QVBoxLayout(variationGroup);
    variations->addWidget(helpLabel(QString(T("%1 из %2 (включая основное PNG)","%1 of %2 (including base)")).arg(qulonglong(shown.image.empty()?0:shown.variations.size()+1)).arg(qulonglong(maxVoiceVariations)),
        T("Одна вариация отображается как обычно. Выбор по таймеру или при смене метки настраивается во вкладке Модель.","One variant behaves as before. Choose timer or marker entry in Model.")));
    for(size_t n=0;n<shown.variations.size();++n){
        auto *row=new QHBoxLayout;variations->addLayout(row);row->addWidget(thumbnail(store,model(),shown.variations[n]));
        row->addWidget(new QLabel(QString(T("Вариация %1","Variant %1")).arg(qulonglong(n+2))),1);
        button(T("Удалить","Remove"),row,[this,n]{
            ensureOwnBase();auto &v=level().variations;if(n>=v.size())return;v.erase(v.begin()+n);refreshEditor();markDirty();
        });
    }
    button(T("+ Вариации PNG","+ PNG variations"),variations,[this]{addVariations();})->setEnabled(!shown.image.empty()&&shown.variations.size()<maxVoiceVariations-1);
    if(sub()){
        auto *label=new QLabel(inheritedIdle?T("IDLE · от родителя","Idle · parent"):T("IDLE · собственные","Idle · custom"));
        inheritedStyle(label,inheritedIdle);vl->addWidget(label);
        auto *actions=new QHBoxLayout;vl->addLayout(actions);
        if(level().ownIdle)button(T("Вернуть IDLE родителя","Reset idle to parent"),actions,[this]{level().ownIdle=false;level().idle.clear();refreshEditor();markDirty();});
        if(!shown.idle.empty()||!level().ownIdle)button(T("Без IDLE","Disable idle"),actions,[this]{level().ownIdle=true;level().idle.clear();refreshEditor();markDirty();});
    }
    auto *modeForm=new QFormLayout;vl->addLayout(modeForm);
    modeForm->addRow(helpLabel(T("Общий случайный таймер IDLE","Shared random idle timer"),T("Случайно выбирает один включённый IDLE без отдельного таймера; затем проверяет его шанс. Отдельный таймер исключает событие из общего списка.","Selects one enabled idle without an independent timer, then rolls its chance. Independent events are excluded from the shared list.")));
    {
        auto *a=number(shown.groupMin,.01,86400,.1,2,T(" с"," s")),*b=number(shown.groupMax,.01,86400,.1,2,T(" с"," s"));
        modeForm->addRow(T("Общий интервал от","Shared min interval"),a);modeForm->addRow(T("Общий интервал до","Shared max interval"),b);inheritedStyle(a,inheritedIdle);inheritedStyle(b,inheritedIdle);
        connect(a,&QDoubleSpinBox::editingFinished,this,[this,a,b,initial=shown.groupMin]{if(a->value()==initial&&sub()&&!level().ownIdle)return;const bool copy=sub()&&!level().ownIdle;ensureOwnIdle();level().groupMin=a->value();level().groupMax=std::max(level().groupMin,b->value());b->setValue(level().groupMax);if(copy)refreshEditor();markDirty();});
        connect(b,&QDoubleSpinBox::editingFinished,this,[this,a,b,initial=shown.groupMax]{if(b->value()==initial&&sub()&&!level().ownIdle)return;const bool copy=sub()&&!level().ownIdle;ensureOwnIdle();level().groupMax=b->value();level().groupMin=std::min(level().groupMax,a->value());a->setValue(level().groupMin);if(copy)refreshEditor();markDirty();});
    }
    for(size_t n=0;n<shown.idle.size();++n){
        const auto &i=shown.idle[n];auto *card=new QGroupBox;vl->addWidget(card);
        auto *box=new QVBoxLayout(card);box->setContentsMargins(6,4,6,4);box->setSpacing(3);auto *row=new QHBoxLayout;box->addLayout(row);
        row->addWidget(thumbnail(store,model(),i.image));auto *enabled=new QCheckBox(T("Включено","Enabled"));enabled->setChecked(i.enabled);enabled->setToolTip(T("Автоматический запуск. Именованный IDLE можно вызвать кнопкой даже при выключенном автозапуске.","Automatic playback. Named idle can still be triggered manually when automatic playback is off."));row->addWidget(enabled);inheritedStyle(enabled,inheritedIdle);
        auto *name=new QLineEdit(qs(i.name));name->setMaxLength(100);name->setPlaceholderText(T("Название для кнопки","Name for button"));row->addWidget(name,1);inheritedStyle(name,inheritedIdle);
        connect(name,&QLineEdit::editingFinished,this,[this,n,name,initial=i.name]{const auto value=name->text().trimmed().toStdString();if(value==initial&&sub()&&!level().ownIdle)return;const bool copy=sub()&&!level().ownIdle;ensureOwnIdle();level().idle[n].name=value;if(copy)refreshEditor();markDirty();});
        connect(enabled,&QCheckBox::toggled,this,[this,n](bool v){const bool copy=sub()&&!level().ownIdle;ensureOwnIdle();level().idle[n].enabled=v;if(copy)refreshEditor();markDirty();});

        auto *media=new QHBoxLayout;box->addLayout(media);
        button(T("PNG / GIF","PNG / GIF"),media,[this,n]{std::string image;Animation clip;if(!importMedia(this,store,model(),selectMedia(this),image,clip))return;ensureOwnIdle();auto &i=level().idle[n];i.image=std::move(image);i.animation=std::move(clip);refreshEditor();markDirty();});
        button(T("Редактор кадров","Frame editor"),media,[this,n,i]{editIdleAnimation(n,i);});
        auto *independent=new QCheckBox(T("Отдельный таймер","Independent timer"));independent->setChecked(i.independent);box->addWidget(independent);inheritedStyle(independent,inheritedIdle);
        connect(independent,&QCheckBox::toggled,this,[this,n](bool value){ensureOwnIdle();level().idle[n].independent=value;refreshEditor();markDirty();});
        auto *form=new QFormLayout;box->addLayout(form);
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
        auto *removeRow=new QHBoxLayout;box->addLayout(removeRow);removeRow->addStretch();
        button(T("Удалить IDLE","Delete idle"),removeRow,[this,n]{
            if(QMessageBox::question(this,T("Удалить IDLE","Delete idle"),T("Удалить этот IDLE из черновика?","Delete this idle from the draft?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
            ensureOwnIdle();auto &v=level().idle;v.erase(v.begin()+n);refreshEditor();markDirty();
        });
    }
        auto *addRow=new QHBoxLayout;vl->addLayout(addRow);
    button(inheritedIdle?T("+ Свой IDLE PNG/GIF","+ Custom idle PNG/GIF"):QString("+ IDLE PNG/GIF"),addRow,[this]{addIdle();});
    button(T("+ IDLE из кадров","+ IDLE from frames"),addRow,[this]{addIdle(true);});vl->addStretch();
    auto *settings=new QWidget;auto *form=new QFormLayout(settings);tabs->addTab(settings,T("Громкость и движение","Voice and motion"));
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
        if(child)w->addItem(T("От родителя: ","Parent: ")+items.value(parent));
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
    if(sub()){auto *hint=new QLabel(T("Серые значения берутся от родителя. Измените поле, чтобы задать своё; «Сброс» вернёт наследование.","Gray values come from the parent. Edit a field to override it; Reset restores inheritance."));hint->setWordWrap(true);outer->addRow(hint);}
    group(T("Громкость (сразу)","Voice (live)"));
    form->addRow(helpLabel(T("В эфире до сохранения или отмены","Live until Save or Discard"),T("Сглаживание, задержка и гистерезис действуют сразу. При отмене черновика восстанавливаются сохранённые настройки. Новая эмоция и метки действуют только после сохранения.","Smoothing, release and hysteresis apply immediately. Discard restores saved settings. New emotions and markers apply only after Save.")));
    field(T("Сглаживание","Smoothing"),m.smooth,p.smooth,Smooth,0,2,.01,2,T(" с"," s"),T("Смягчает спад громкости.","Smooths falling volume."));
    field(T("Задержка спада","Release delay"),m.release,p.release,Release,0,3,.01,2,T(" с"," s"),T("Сколько ждать перед переходом к более тихой метке.","How long to wait before switching to a quieter marker."));
    field(T("Гистерезис","Hysteresis"),m.hysteresis,p.hysteresis,Hysteresis,0,10,.5,1,T(" дБ"," dB"),T("Запас ниже текущей метки для предотвращения дребезга.","Extra margin below the current marker to prevent flickering."));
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
void Window::addEmotion(){
    bool ok=false;const auto name=QInputDialog::getText(this,T("Новая эмоция","New emotion"),T("Название","Name"),QLineEdit::Normal,T("Эмоция","Emotion"),&ok).trimmed();
    if(!ok||name.isEmpty())return;
    // Скопировать параметры для будущего переопределения, но PNG наследуются по умолчанию.
    Submodel s;static_cast<VoiceProfile&>(s)=model();s.levels.clear();
    s.id=QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();s.name=name.toStdString();
    syncMarkers(model(),s);selectEditor(-1);model().submodels.push_back(std::move(s));
    selectEditor(int(model().submodels.size())-1);refreshEmotions();markDirty();pages->setCurrentIndex(0);
}
void Window::addLayer(bool sequence){
    Layer l;l.id=QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
    l.name=(T("Слой ","Layer ")+QString::number(model().layers.size()+1)).toStdString();
    if(sequence){
        auto result=editAnimation(this,store,model(),{},{});if(!result||result->empty())return;
        l.animation=std::move(*result);l.image=l.animation.front().image;
    }else if(!importMedia(this,store,model(),selectMedia(this),l.image,l.animation))return;
    model().layers.push_back(std::move(l));refreshLayers();markDirty();
}
void Window::layerOptions(QVBoxLayout *box,size_t n){
    const auto &layer=model().layers[n];
    auto *motion=new QHBoxLayout;box->addLayout(motion);
    auto follow=[&](QString text,bool Layer::*flag){
        auto *w=new QCheckBox(text);motion->addWidget(w);w->setChecked(layer.*flag);
        connect(w,&QCheckBox::toggled,this,[this,n,flag](bool on){model().layers[n].*flag=on;markDirty();});
    };
    follow(T("Дрожание","Shake"),&Layer::followShake);
    follow(T("Дыхание","Breathing"),&Layer::followBreath);
    follow(T("Качание","Sway"),&Layer::followSway);
    auto *expand=new QPushButton(T("Метки и положение","Markers and placement"));expand->setCheckable(true);
    box->addWidget(expand);
    auto *panel=new QWidget;box->addWidget(panel);panel->hide();
    connect(expand,&QPushButton::toggled,panel,&QWidget::setVisible);
    auto *layout=new QVBoxLayout(panel);
    auto *only=new QCheckBox(T("Только выбранные метки","Only selected markers"));
    only->setChecked(layer.restricted);layout->addWidget(only);
    auto *choices=new QWidget;layout->addWidget(choices);
    auto *grid=new QGridLayout(choices);choices->setVisible(layer.restricted);
    connect(only,&QCheckBox::toggled,this,[this,n,choices](bool on){
        model().layers[n].restricted=on;choices->setVisible(on);markDirty();
    });
    std::set<int> dbs;
    for(const auto &l:model().levels)dbs.insert(l.db);
    for(const auto &sub:model().submodels)for(const auto &l:sub.levels)dbs.insert(l.db);
    auto *selector=new ScrollSafe<QComboBox>;int pos=0;
    for(int db:dbs){
        const auto label=QString::number(db)+T(" дБ"," dB");
        selector->addItem(label,db);
        auto *check=new QCheckBox(label);grid->addWidget(check,pos/3,pos%3);++pos;
        check->setChecked(layer.markers.count(db)!=0);
        connect(check,&QCheckBox::toggled,this,[this,n,db](bool on){
            auto &set=model().layers[n].markers;if(on)set.insert(db);else set.erase(db);markDirty();
        });
    }
    layout->addWidget(helpLabel(T("Положение на метке","Marker placement"),T("Одинаковые дБ у эмоций используют одно положение. Фильтр меток действует даже при удержании клавиши.","Equal dB markers share a pose across emotions. Marker restrictions also apply to held layers.")));
    layout->addWidget(selector);
    auto *custom=new QCheckBox(T("Своё положение (снять для сброса)","Override placement (uncheck to reset)"));layout->addWidget(custom);
    auto *reset=button(T("Вернуть общее положение","Reset placement"),layout,[custom]{custom->setChecked(false);});
    reset->setEnabled(false);
    auto *form=new QFormLayout;layout->addLayout(form);
    auto *x=number(0,-8192,8192,1,1," px"),*y=number(0,-8192,8192,1,1," px");
    auto *scale=number(100,1,400,1,1," %"),*angle=number(0,-180,180,1,1,"°");
    form->addRow("X",x);form->addRow("Y",y);form->addRow(T("Масштаб","Scale"),scale);form->addRow(T("Поворот","Rotation"),angle);
    auto refresh=[this,n,selector,custom,x,y,scale,angle,reset]{
        const auto &l=model().layers[n];int db=selector->currentData().toInt();auto p=l.pose(db);
        QSignalBlocker a(custom),b(x),c(y),d(scale),e(angle);
        custom->setChecked(l.poses.count(db)!=0);reset->setEnabled(custom->isChecked());
        x->setValue(p.x);y->setValue(p.y);scale->setValue(p.scale*100);angle->setValue(p.angle);
        for(auto *w:{x,y,scale,angle})w->setEnabled(custom->isChecked());
    };
    refresh();connect(selector,&QComboBox::currentIndexChanged,this,refresh);
    connect(expand,&QPushButton::toggled,this,refresh);
    connect(custom,&QCheckBox::toggled,this,[this,n,selector,refresh](bool on){
        auto &l=model().layers[n];int db=selector->currentData().toInt();
        if(on)l.poses.emplace(db,l.pose(db));else l.poses.erase(db);
        refresh();markDirty();
    });
    for(auto *w:{x,y,scale,angle})connect(w,&QDoubleSpinBox::valueChanged,this,[this,n,selector,x,y,scale,angle](double){
        model().layers[n].poses[selector->currentData().toInt()]={x->value(),y->value(),scale->value()/100,angle->value()};markDirty();
    });
    for(size_t j=0;j<layer.events.size();++j){
        const auto &e=layer.events[j];
        auto event=[this,n,j]() -> LayerIdle& {return model().layers[n].events[j];};
        auto *group=new QGroupBox(QString("IDLE %1").arg(int(j+1)));box->addWidget(group);
        auto *rows=new QVBoxLayout(group);auto *media=new QHBoxLayout;rows->addLayout(media);
        media->addWidget(thumbnail(store,model(),e.image));
        button("PNG / GIF",media,[this,event]{
            LayerIdle tmp;if(!importMedia(this,store,model(),selectMedia(this),tmp.image,tmp.animation))return;
            event().image=tmp.image;event().animation=std::move(tmp.animation);refreshLayers();markDirty();
        });
        button(T("Кадры","Frames"),media,[this,event]{
            auto result=editAnimation(this,store,model(),event().animation,event().image);
            if(!result||result->empty())return;
            event().animation=std::move(*result);event().image=event().animation.front().image;refreshLayers();markDirty();
        });
        auto flag=[&](QString text,bool LayerIdle::*member){
            auto *w=new QCheckBox(text);rows->addWidget(w);w->setChecked(e.*member);
            connect(w,&QCheckBox::toggled,this,[this,event,member](bool on){event().*member=on;markDirty();});
        };
        flag(T("Автозапуск","Enabled"),&LayerIdle::enabled);
        flag(T("Показывать и на скрытом слое","Reveal hidden layer"),&LayerIdle::reveal);
        flag(T("Продолжать при смене метки","Continue across markers"),&LayerIdle::keep);
        auto *fields=new QFormLayout;rows->addLayout(fields);
        auto *lo=number(e.minSeconds,.01,86400,.1,2," s"),*hi=number(e.maxSeconds,e.minSeconds,86400,.1,2," s");
        fields->addRow(T("Интервал от","Interval min"),lo);fields->addRow(T("До","Max"),hi);
        connect(lo,&QDoubleSpinBox::valueChanged,this,[this,event,hi](double v){event().minSeconds=v;hi->setMinimum(v);markDirty();});
        connect(hi,&QDoubleSpinBox::valueChanged,this,[this,event](double v){event().maxSeconds=v;markDirty();});
        if(e.animation.empty()){
            auto *duration=number(e.duration,.01,86400,.01,2," s");fields->addRow(T("Длительность","Duration"),duration);
            connect(duration,&QDoubleSpinBox::valueChanged,this,[this,event](double v){event().duration=v;markDirty();});
        }
        auto *chance=number(e.chance,0,100,1,0," %");fields->addRow(T("Шанс","Chance"),chance);
        connect(chance,&QDoubleSpinBox::valueChanged,this,[this,event](double v){event().chance=int(v);markDirty();});
        button(T("Удалить IDLE","Delete IDLE"),rows,[this,n,j]{
            if(QMessageBox::question(this,"IDLE",T("Удалить событие?","Delete event?"))!=QMessageBox::Yes)return;
            auto &events=model().layers[n].events;events.erase(events.begin()+j);refreshLayers();markDirty();
        });
    }
    button(T("+ IDLE слоя","+ Layer idle"),box,[this,n]{
        LayerIdle e;if(!importMedia(this,store,model(),selectMedia(this),e.image,e.animation))return;
        model().layers[n].events.push_back(std::move(e));refreshLayers();markDirty();
    });
}
void Window::refreshLayers(){
    if(layerPanel){
        for(auto *child:layerPanel->findChildren<QObject*>())QObject::disconnect(child,nullptr,this,nullptr);
        layerLayout->removeWidget(layerPanel);layerPanel->hide();layerPanel->deleteLater();
    }
    layerPanel=new QWidget;layerLayout->addWidget(layerPanel);
    auto *list=new QVBoxLayout(layerPanel);list->setContentsMargins(0,0,0,0);list->setSpacing(5);
    if(model().layers.empty())list->addWidget(new QLabel(T("Нет слоёв","No layers")));
    for(size_t n=0;n<model().layers.size();++n){
        const auto &l=model().layers[n];auto *card=new QGroupBox;list->addWidget(card);auto *box=new QVBoxLayout(card);
        auto *row=new QHBoxLayout;box->addLayout(row);row->addWidget(thumbnail(store,model(),l.image));
        auto *name=new QLineEdit(qs(l.name));name->setMaxLength(100);row->addWidget(name,1);
        connect(name,&QLineEdit::editingFinished,this,[this,n,name]{
            auto v=name->text().trimmed();if(v.isEmpty()){name->setText(qs(model().layers[n].name));return;}
            model().layers[n].name=v.toStdString();markDirty();
        });
        auto *enabled=new QCheckBox(T("Сразу включён","Initially visible"));enabled->setChecked(l.enabled);row->addWidget(enabled);
        connect(enabled,&QCheckBox::toggled,this,[this,n](bool v){model().layers[n].enabled=v;markDirty();});
        auto *media=new QHBoxLayout;box->addLayout(media);
        button("PNG / GIF",media,[this,n]{
            std::string image;Animation clip;if(!importMedia(this,store,model(),selectMedia(this),image,clip))return;
            auto &l=model().layers[n];l.image=std::move(image);l.animation=std::move(clip);refreshLayers();markDirty();
        });
        button(T("Редактор кадров","Frame editor"),media,[this,n]{
            auto &l=model().layers[n];auto result=editAnimation(this,store,model(),l.animation,l.image);if(!result||result->empty())return;
            l.animation=std::move(*result);l.image=l.animation.front().image;refreshLayers();markDirty();
        });
        auto *behind=new QCheckBox(T("Позади модели","Behind avatar"));behind->setChecked(l.behind);box->addWidget(behind);
        connect(behind,&QCheckBox::toggled,this,[this,n](bool v){model().layers[n].behind=v;markDirty();});
        auto *form=new QFormLayout;box->addLayout(form);
        auto *trigger=new ScrollSafe<QComboBox>;
        trigger->addItems({T("Вручную","Manual"),T("По эмоции","By emotion"),T("По громкости","By volume"),T("Эмоция и громкость","Emotion and volume")});
        trigger->setCurrentIndex(int(l.trigger));form->addRow(helpLabel(T("Активация","Activation"),T("Автоматический слой включается по условию. Переключение в доке или биндами переопределяет условие до его следующего изменения; удержание временно показывает слой.","Automatic layers follow their condition. Toggle in dock or via hotkeys overrides it until the condition next changes; hold temporarily shows the layer.")),trigger);
        auto *emotion=new ScrollSafe<QComboBox>;emotion->addItem(T("Основная модель","Base model"),QString());
        for(const auto &e:model().submodels)emotion->addItem(qs(e.name),qs(e.id));
        int emotionIndex=emotion->findData(qs(l.emotionId));
        if(emotionIndex<0){emotion->addItem(T("Эмоция отсутствует","Emotion unavailable"),qs(l.emotionId));emotionIndex=emotion->count()-1;}
        emotion->setCurrentIndex(emotionIndex);form->addRow(T("Эмоция","Emotion"),emotion);
        auto *minimum=new ScrollSafe<QSpinBox>,*maximum=new ScrollSafe<QSpinBox>;
        for(auto *w:{minimum,maximum}){w->setRange(-60,0);w->setSuffix(T(" дБ"," dB"));w->setKeyboardTracking(false);}
        minimum->setValue(l.minDb);maximum->setValue(l.maxDb);
        form->addRow(helpLabel(T("Метка от","Marker from"),T("Диапазон активной метки, а не мгновенного сигнала. -60 дБ означает молчание.","Range of the active marker, not instantaneous audio. -60 dB is silence.")),minimum);
        form->addRow(T("Метка до","Marker to"),maximum);
        auto updateControls=[enabled,emotion,minimum,maximum](int mode){
            enabled->setEnabled(mode==0);emotion->setEnabled(mode==1||mode==3);
            minimum->setEnabled(mode>=2);maximum->setEnabled(mode>=2);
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
        auto field=[&](const QString &label,double value,double lo,double hi,double step,double factor,double Layer::*member,const QString &suffix){
            auto *w=number(value*factor,lo,hi,step,1,suffix);form->addRow(label,w);
            connect(w,&QDoubleSpinBox::valueChanged,this,[this,n,member,factor](double v){model().layers[n].*member=v/factor;markDirty();});
        };
        field("X",l.x,-8192,8192,1,1,&Layer::x," px");
        field("Y",l.y,-8192,8192,1,1,&Layer::y," px");
        field(T("Масштаб","Scale"),l.scale,1,400,1,100,&Layer::scale," %");
        field(T("Поворот","Rotation"),l.angle,-180,180,1,1,&Layer::angle,"°");
        layerOptions(box,n);
        auto *actions=new QHBoxLayout;box->addLayout(actions);
        button(T("Выше в списке","Move up"),actions,[this,n]{if(n){std::swap(model().layers[n],model().layers[n-1]);refreshLayers();markDirty();}})->setEnabled(n>0);
        button(T("Ниже в списке","Move down"),actions,[this,n]{if(n+1<model().layers.size()){std::swap(model().layers[n],model().layers[n+1]);refreshLayers();markDirty();}})->setEnabled(n+1<model().layers.size());
        actions->addStretch();
        button(T("Удалить слой","Delete layer"),actions,[this,n]{
            if(QMessageBox::question(this,T("Удалить слой","Delete layer"),T("Удалить слой из черновика?","Delete layer from draft?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
            auto &layers=model().layers;layers.erase(layers.begin()+n);refreshLayers();markDirty();
        });
    }
    list->addStretch();
}
QWidget *Window::createEmotionDock(){
    auto *dock=new EmotionDock;quickDock=dock;
    auto *root=new QVBoxLayout(dock);root->setContentsMargins(4,4,4,4);root->setSpacing(4);
    auto *bar=new QHBoxLayout;root->addLayout(bar);
    auto *scroll=new QScrollArea;scroll->setWidgetResizable(true);root->addWidget(scroll);
    auto *body=new QWidget;scroll->setWidget(body);auto *contents=new QVBoxLayout(body);contents->setContentsMargins(4,4,4,4);
    auto block=[&](QString title,QString key,QVBoxLayout *&layout){
        auto *group=new QGroupBox(title);contents->addWidget(group);layout=new QVBoxLayout(group);layout->setContentsMargins(6,6,6,6);layout->setSpacing(3);
        auto *toggle=new QPushButton(title);toggle->setCheckable(true);toggle->setChecked(store.dockBlockVisible(key));bar->addWidget(toggle);
        group->setVisible(toggle->isChecked());
        connect(toggle,&QPushButton::toggled,group,[this,group,key](bool on){group->setVisible(on);store.saveDockBlock(key,on);});
    };
    block(T("Эмоции","Emotions"),"dockEmotions",quickLayout);
    block("IDLE","dockIdle",quickIdleLayout);block(T("Слои","Layers"),"dockLayers",quickLayerLayout);contents->addStretch();
    refreshEmotionDock();
    // Только ID активной эмоции 5 раз/с; список IDLE обновляем при изменении, без предпросмотра.
    connect(&dock->timer,&QTimer::timeout,this,[this]{
        const auto active=engine.activeEmotion();
        for(auto &[id,b]:quickButtons)if(b->isChecked()!=(id==active)){QSignalBlocker guard(b);b->setChecked(id==active);}
        if(active!=quickEmotionId)refreshQuickIdle();
        if(!quickLayerButtons.empty()){
            const auto layers=engine.activeLayers();
            for(auto &[id,b]:quickLayerButtons)if(b->isChecked()!=bool(layers.count(id))){QSignalBlocker guard(b);b->setChecked(layers.count(id)!=0);}
        }
    });
    return dock;
}
void Window::refreshEmotionDock(){
    if(!quickDock)return;
    quickButtons.clear();
    while(auto *item=quickLayout->takeAt(0)){delete item->widget();delete item;}
    if(savedModel().submodels.empty())quickLayout->addWidget(new QLabel(T("Нет эмоций","No emotions")));
    const auto active=engine.activeEmotion();
    for(const auto &emotion:savedModel().submodels){
        auto *b=new QPushButton(qs(emotion.name));b->setCheckable(true);b->setChecked(emotion.id==active);quickLayout->addWidget(b);
        quickButtons.emplace(emotion.id,b);
        connect(b,&QPushButton::clicked,this,[this,modelId=savedModel().id,id=emotion.id]{engine.triggerEmotion(modelId,id);refreshQuickIdle();});
    }
    quickLayerButtons.clear();
    while(auto *item=quickLayerLayout->takeAt(0)){delete item->widget();delete item;}
    const auto layers=engine.activeLayers();
    if(savedModel().layers.empty())quickLayerLayout->addWidget(new QLabel(T("Нет слоёв","No layers")));
    for(const auto &l:savedModel().layers){
        auto *b=new QPushButton(qs(l.name));b->setCheckable(true);b->setChecked(layers.count(l.id)!=0);quickLayerLayout->addWidget(b);quickLayerButtons.emplace(l.id,b);
        connect(b,&QPushButton::clicked,this,[this,modelId=savedModel().id,id=l.id]{engine.toggleLayer(modelId,id);});
    }
    refreshQuickIdle(true);
}
void Window::refreshQuickIdle(bool force){
    if(!quickDock)return;
    const auto active=engine.activeEmotion();
    const auto modelId=savedModel().id;
    if(!force&&quickModelId==modelId&&quickEmotionId==active)return;
    const auto p=resolveProfile(savedModel(),active);
    std::vector<std::tuple<int,size_t,std::string>> buttons;
    for(const auto &l:p.levels)for(size_t n=0;n<l.idle.size();++n){
        const auto &i=l.idle[n];if(!i.name.empty()&&(!i.image.empty()||!i.animation.empty()))buttons.emplace_back(l.db,n,i.name);
    }
    if(quickModelId==modelId&&quickEmotionId==active&&quickIdleSignature==buttons)return;
    quickModelId=modelId;quickEmotionId=active;quickIdleSignature=buttons;
    while(auto *item=quickIdleLayout->takeAt(0)){if(auto *w=item->widget()){w->hide();w->deleteLater();}delete item;}
    if(buttons.empty())quickIdleLayout->addWidget(new QLabel(T("Назовите IDLE в редакторе","Name an idle in the editor")));
    for(const auto &[db,index,name]:buttons){
        auto *b=new QPushButton(qs(name));quickIdleLayout->addWidget(b);
        b->setToolTip(QString(T("Метка %1 дБ · проиграть один раз","Marker %1 dB · play once")).arg(db));
        connect(b,&QPushButton::clicked,this,[this,modelId,active,db,index,name]{engine.triggerIdle(modelId,active,db,index,name);});
    }
}
void Window::refreshEmotions(){
    emotionButtons.clear();
    if(emotionPanel){
        for(auto *child:emotionPanel->findChildren<QObject*>())QObject::disconnect(child,nullptr,this,nullptr);
        emotionLayout->removeWidget(emotionPanel);emotionPanel->hide();emotionPanel->deleteLater();
    }
    emotionPanel=new QWidget;emotionLayout->addWidget(emotionPanel);
    auto *list=new QVBoxLayout(emotionPanel);list->setContentsMargins(0,0,0,0);
    if(model().submodels.empty())list->addWidget(new QLabel(T("Пока нет эмоций.","No emotions yet.")));
    for(size_t n=0;n<model().submodels.size();++n){
        const auto &em=model().submodels[n];
        auto *card=new QGroupBox;auto *layout=new QVBoxLayout(card);list->addWidget(card);
        auto *row=new QHBoxLayout;layout->addLayout(row);row->addWidget(thumbnail(store,model(),resolveProfile(model(),em.id).levels.front().image));
        auto *activateButton=new QPushButton(qs(em.name));activateButton->setCheckable(true);row->addWidget(activateButton,1);
        emotionButtons.emplace(em.id,activateButton);
        connect(activateButton,&QPushButton::clicked,this,[this,id=em.id]{engine.triggerEmotion(model().id,id);});
        auto *hold=new QPushButton(T("Удерживать","Hold"));row->addWidget(hold);
        const bool committed=std::any_of(savedModel().submodels.begin(),savedModel().submodels.end(),[&](const auto &e){return e.id==em.id;});activateButton->setEnabled(committed);hold->setEnabled(committed);
        connect(hold,&QPushButton::pressed,this,[this,id=em.id]{engine.holdSubmodel(model().id,id,true);});
        connect(hold,&QPushButton::released,this,[this,id=em.id]{engine.holdSubmodel(model().id,id,false);});
        auto *actions=new QHBoxLayout;layout->addLayout(actions);
        button(T("Настроить","Edit"),actions,[this,n]{selectEditor(int(n));pages->setCurrentIndex(0);});
        button(T("Копия","Copy"),actions,[this,n]{
            auto copy=model().submodels[n];copy.id=QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();copy.name+=T(" (копия)"," (copy)").toStdString();
            selectEditor(-1);model().submodels.push_back(std::move(copy));selectEditor(int(model().submodels.size())-1);refreshEmotions();markDirty();
        });
        button(T("Имя","Name"),actions,[this,n]{
            bool ok=false;auto name=QInputDialog::getText(this,T("Имя эмоции","Emotion name"),T("Название","Name"),QLineEdit::Normal,qs(model().submodels[n].name),&ok).trimmed();
            if(ok&&!name.isEmpty()){model().submodels[n].name=name.toStdString();refreshEditBox();refreshEmotions();markDirty();}
        });
        if(!em.defaultImage.empty())button(T("Сброс старого PNG","Clear legacy PNG"),layout,[this,n]{model().submodels[n].defaultImage.clear();refreshEditor();refreshEmotions();markDirty();});
        button(T("Удалить","Delete"),actions,[this,n]{
            if(QMessageBox::question(this,T("Удалить эмоцию","Delete emotion"),T("Удалить эмоцию?","Delete emotion?"))!=QMessageBox::Yes)return;
            selectEditor(-1);auto &v=model().submodels;v.erase(v.begin()+n);refreshEditBox();refreshEmotions();markDirty();
        });
    }
    list->addStretch();
}
void Window::updatePreview(){
    if(!previewToggle->isChecked()&&pages->currentIndex()==1){
        const auto active=engine.activeEmotion();
        for(auto &[id,b]:emotionButtons)if(b->isChecked()!=(id==active)){QSignalBlocker guard(b);b->setChecked(id==active);}
        return;
    }
    const auto next=engine.preview();
    const auto &old=preview->data;
    const bool layersChanged=next.layers.size()!=old.layers.size()||!std::equal(next.layers.begin(),next.layers.end(),old.layers.begin(),[](const auto &a,const auto &b){
        return a.image.cacheKey()==b.image.cacheKey()&&a.x==b.x&&a.y==b.y&&a.scale==b.scale&&a.angle==b.angle&&a.behind==b.behind&&a.shake==b.shake&&a.breath==b.breath&&a.sway==b.sway;
    });
    const bool changed=layersChanged||next.image.cacheKey()!=old.image.cacheKey()||next.width!=old.width||next.height!=old.height||
        next.frame.scale!=old.frame.scale||next.frame.dx!=old.frame.dx||next.frame.dy!=old.frame.dy||next.frame.angle!=old.frame.angle;
    preview->data=next;
    if(preview->isVisible()&&changed)preview->update();
    for(auto &[id,b]:emotionButtons)if(b->isChecked()!=(id==next.frame.emotionId)){QSignalBlocker guard(b);b->setChecked(id==next.frame.emotionId);}
    const int newLevel=(sub()?sub()->id:std::string{})==next.frame.emotionId?int(next.frame.level):-1;
    const bool meterChanged=int(meter->db)!=int(next.frame.db)||meter->level!=newLevel;
    meter->db=next.frame.db;meter->level=newLevel;if(meter->isVisible()&&meterChanged)meter->update();
    const auto &p=preview->data;
    const double memory=double(p.width)*p.height*4*p.textures/1048576.;
    const auto text=QString(T("%1 дБ · %2×%3 · %4 PNG / %5 MiB%6","%1 dB · %2×%3 · %4 PNG / %5 MiB%6")).arg(meter->db,0,'f',1).arg(p.width).arg(p.height)
        .arg(qulonglong(p.textures)).arg(memory,0,'f',1).arg(p.loading?T("\nЗагрузка модели…","\nLoading model…"):QString());
    if(status->text()!=text)status->setText(text);
}
}
