// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "engine.hpp"
#include "store.hpp"
#include "hotkeys.hpp"
#include <QPushButton>
#include <QTabWidget>
#include <QCheckBox>
#include <QWidget>
#include <QComboBox>
#include <QLabel>
#include <QSpinBox>
#include <QTimer>
#include <QPointer>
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
    Engine::Preview data;
protected:
    void paintEvent(QPaintEvent*)override;
};
class Window : public QWidget {
public:
    Window(Engine &engine,Store store,QWidget *parent);
    ~Window()override;
    QWidget *createEmotionDock();
protected:
    void showEvent(QShowEvent*)override;
    void hideEvent(QHideEvent*)override;
    void closeEvent(QCloseEvent*)override;
private:
    Engine &engine;
    Store store;
    Hotkeys hotkeys;
    std::vector<Model> models;
    Model draft;
    bool dirty=false;
    QPushButton *saveButton;
    int index=0, mark=0, editSub=-1;
    QComboBox *modelBox,*audioBox,*defaultAudioBox,*editBox;
    QComboBox *modelMode;
    QSpinBox *modelMs;
    QCheckBox *customMs;
    void layerOptions(QVBoxLayout *box,size_t n);
    QSpinBox *canvasWidth,*canvasHeight,*thresholdBox;
    QPushButton *applyThreshold,*resetMarkers;
    MeterWidget *meter;
    PreviewWidget *preview;
    QLabel *status;
    QCheckBox *previewToggle;
    QTabWidget *pages;
    QVBoxLayout *emotionLayout;
    QWidget *emotionPanel=nullptr;
    QVBoxLayout *layerLayout;
    QWidget *layerPanel=nullptr;
    std::map<std::string,QPushButton*> emotionButtons;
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
    void refreshAudio();
    void refreshEditor();
    void refreshEmotions();
    void refreshEmotionDock();
    void refreshQuickIdle(bool force=false);
    void ensureOwnIdle();
    void addEmotion();
    void updateActivity();
    void refreshMarks();
    void refreshCanvas();
    void applyCanvas();
    void canvasFromPng();
    void markDirty();
    bool commitDraft();
    bool resolveDirty();
    void loadDraft();
    void refreshLayers();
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
