// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "engine.hpp"
#include "store.hpp"
#include "hotkeys.hpp"
#include <QPushButton>
#include <QTabWidget>
#include <QCheckBox>
#include <QWidget>
#include <QListWidget>
#include <QSplitter>
#include <QLineEdit>
#include <QComboBox>
#include <QLabel>
#include <QSpinBox>
#include <QTimer>
#include <QPointer>
#include <QCache>
#include <QScrollArea>
#include <QTabBar>
#include <QVBoxLayout>
#include <QWidget>
#include <functional>
#include <tuple>
namespace mizer {
class MeterWidget : public QWidget {
public:
    explicit MeterWidget(QWidget *parent=nullptr);
    std::vector<int> marks;
    int selected=0, level=0;
    bool editable=true,inherited=false;
    double db=-60;
    std::function<void(int)> selectMark;
    std::function<void(int)> addMark;
    std::function<void(int,int)> moveMark;
protected:
    void paintEvent(QPaintEvent*)override;
    void mousePressEvent(QMouseEvent*)override;
    void mouseMoveEvent(QMouseEvent*)override;
    void mouseReleaseEvent(QMouseEvent*)override;
    void mouseDoubleClickEvent(QMouseEvent*)override;
private:
    int pixel(int value)const;
    int value(double x)const;
    int dragging=-1, proposed=-60;
};
class PreviewWidget : public QWidget {
public:
    using QWidget::QWidget;
    Engine::Preview data,previous;
    int background=0;
    bool grid=false,compare=false;
    std::string solo;
    void keyPressEvent(QKeyEvent*)override;
    double zoom=1;
    std::function<void(double,double,bool)> drag;
    QPointF start;
    void mousePressEvent(QMouseEvent*)override;
    void mouseMoveEvent(QMouseEvent*)override;
    void mouseReleaseEvent(QMouseEvent*)override;
protected:
    void paintEvent(QPaintEvent*)override;
};
class Window : public QWidget {
public:
    Window(Engine &engine,Store store,QWidget *parent);
    ~Window()override;
    QWidget *createEmotionDock();
protected:
    void dragEnterEvent(QDragEnterEvent *)override;
    void dropEvent(QDropEvent *)override;
    void showEvent(QShowEvent*)override;
    void hideEvent(QHideEvent*)override;
    void closeEvent(QCloseEvent*)override;
private:
    Engine &engine;
    Store store;
    Hotkeys hotkeys;
    std::vector<Model> models;
    Model draft,checkpoint;
    std::vector<Model> past,future;
    QPushButton *undoButton,*redoButton;
    void restoreEdit(bool redo);
    void batchLayers();
    void looks();
    QTabBar *workspace=nullptr,*settingsNav=nullptr,*pluginNav=nullptr;
    QScrollArea *inspector=nullptr,*gallery=nullptr;
    QPushButton *libraryToggle=nullptr;
    QLabel *modelTitle=nullptr,*hint=nullptr;
    QWidget *libraryPane=nullptr,*stage=nullptr,*emotionBar=nullptr,*voiceBar=nullptr,*markerSettings=nullptr,*simulationBar=nullptr;
    QPushButton *addEmotionButton=nullptr,*manageEmotions=nullptr;
    std::map<std::string,QPushButton*> testLayerButtons;
    QVBoxLayout *mainLayout=nullptr,*stageLayout=nullptr;
    QCache<QString,QImage> artwork{96};
    size_t sheet=0;
    int mode=0,dragDb=-60;
    bool localPose=false,galleryOpen=false,allLayerMarks=false;
    QListWidget *objectList=nullptr;
    std::string revealLayer;
    std::optional<Pose> copiedPose;
    std::string layerState() {return sub()?sub()->id:std::string{};}
    std::optional<int> layerScope() {return allLayerMarks?std::nullopt:std::optional<int>{level().db};}
    Pose editingPose(const Layer &l) {return layerPose(draft,l,layerState(),allLayerMarks?-60:level().db);}
    std::set<std::string> selectedObjects() const;
    void deleteSelectedObjects();
    void moveSelectedObjects(int direction);
    void changeMode(int);
    void refreshStudio();
    void showActions(QVBoxLayout*);
    void showGallery(QVBoxLayout*);
    void setGallery(bool);
    void selectSettings(int);
    void syncTestButtons();
    void anchorDialog(size_t);
    void tryLook(const std::set<std::string>&);
    std::set<std::string> currentLook();
    QImage sprite(const std::string&);
    QPixmap portrait(const std::set<std::string>&,int);
    bool draggingPart=false;
    bool dirty=false;
    QPushButton *saveButton;
    int index=0, mark=0, editSub=-1;
    QListWidget *library;
    QLineEdit *search;
    QSplitter *panes;
    QHBoxLayout *strip;
    QTabBar *editBox;
    QComboBox *target=nullptr;
    QWidget *cardBody(QVBoxLayout *,QString,QString,const std::string &);
    QCheckBox *inactive;
    int section=0,dragLayer=-1;
    void refreshOutputs();
    void updateTarget();
    std::shared_ptr<Engine> dockOwner;
    Engine &dockPlayer();
    const Model &dockModel();
    QComboBox *modelMode;
    QSpinBox *modelMs;
    void layerOptions(QVBoxLayout *box,size_t n);
    QSpinBox *canvasWidth,*canvasHeight,*thresholdBox;
    QPushButton *applyThreshold,*resetMarkers;
    MeterWidget *meter;
    PreviewWidget *preview;
    QLabel *status;
    QCheckBox *previewToggle;
    QTabWidget *pages;
    QWidget *emotionActions;
    QPushButton *clearLegacy;
    QWidget *emotionPanel=nullptr;
    QVBoxLayout *layerLayout;
    QWidget *layerPanel=nullptr;

    QPointer<QWidget> quickDock;
    QVBoxLayout *quickLayout=nullptr,*quickIdleLayout=nullptr,*quickLayerLayout=nullptr;
    std::string quickModelId,quickEmotionId;
    std::vector<std::tuple<int,size_t,std::string>> quickIdleSignature;
    std::map<std::string,QPushButton*> quickButtons,quickLayerButtons;
    QWidget *editor=nullptr;
    QTabWidget *editorTabs=nullptr;
    QVBoxLayout *editorLayout;
    QTimer uiTimer,reconnectTimer;
    Model &model(){return draft;}
    const Model &savedModel()const{return models[size_t(index)];}
    Submodel *sub(){return editSub<0?nullptr:&model().submodels[size_t(editSub)];}
    VoiceProfile &profile(){return sub()?static_cast<VoiceProfile&>(*sub()):static_cast<VoiceProfile&>(model());}
    Level &level(){return profile().levels[size_t(mark)];}
    void refreshEditBox();
    void selectEditor(int i);
    void exportModel();
    void importModel();
    void refreshModels();

    void refreshEditor();
    void refreshEmotions();
    void refreshEmotionDock();
    void refreshQuickIdle(bool force=false);
    void ensureOwnIdle();
    void addEmotion();
    void updateActivity();
    void refreshMarks();
    void refreshSimulationColor(int db);
    void refreshCanvas();
    void applyCanvas();
    void canvasFromPng();
    void markDirty();
    bool commitDraft();
    bool resolveDirty();
    void loadDraft();
    void refreshLayers(bool rebuildList=true);
    void addLayer(bool sequence);
    void activate(int);
    void addModel();
    void renameModel();
    void duplicateModel();
    void deleteModel();
    void addLevel(int);
    void removeLevel();
    bool moveLevel(int,int);
    void importBase();
    void ensureOwnBase();
    void addVariations();
    void addIdle(bool sequence=false);
    void editBaseAnimation();
    void editIdleAnimation(size_t index,const Idle &shown);
    void updatePreview();
};
}


