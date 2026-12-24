// SPDX-License-Identifier: GPL-2.0-or-later
#include "animation_dialog.hpp"
#include "i18n.hpp"
#include <QDialog>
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
std::optional<Animation> editAnimation(QWidget *parent,const Store &store,const Model &model,const Animation &initial,const std::string &base){
    struct Entry{std::string file;QString external;double seconds;};
    std::vector<Entry> entries;
    for(const auto &f:initial)entries.push_back({f.image,{},f.seconds});
    if(entries.empty()&&!base.empty())entries.push_back({base,{},.12});
    QDialog dialog(parent);dialog.setWindowTitle(T("Редактор кадров PNG","PNG frame editor"));dialog.resize(480,440);
    auto *root=new QVBoxLayout(&dialog);
    auto *hint=new QLabel(T("Порядок сверху вниз. Выберите кадр и задайте его длительность. GIF после импорта также можно редактировать здесь.","Top-to-bottom playback. Select a frame and set its duration. Imported GIF frames can also be edited here."));
    hint->setWordWrap(true);root->addWidget(hint);
    auto *list=new QListWidget;list->setIconSize(QSize(44,44));root->addWidget(list,1);
    auto *timing=new QHBoxLayout;root->addLayout(timing);timing->addWidget(new QLabel(T("Длительность кадра","Frame duration")));
    auto *duration=new QDoubleSpinBox;duration->setRange(minFrameSeconds,maxFrameSeconds);duration->setDecimals(3);duration->setSingleStep(.02);duration->setSuffix(" s");duration->setKeyboardTracking(false);timing->addWidget(duration);
    auto *total=new QLabel;timing->addWidget(total,1);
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
        updateTotal();
    };
    QObject::connect(list,&QListWidget::currentRowChanged,&dialog,[&](int row){QSignalBlocker guard(duration);duration->setEnabled(row>=0);if(row>=0)duration->setValue(entries[size_t(row)].seconds);});
    QObject::connect(duration,qOverload<double>(&QDoubleSpinBox::valueChanged),&dialog,[&](double value){int row=list->currentRow();if(row<0)return;entries[size_t(row)].seconds=value;list->item(row)->setText(title(size_t(row)));updateTotal();});
    auto *actions=new QHBoxLayout;root->addLayout(actions);
    auto addButton=[&](QString label,auto fn){auto *b=new QPushButton(label);actions->addWidget(b);QObject::connect(b,&QPushButton::clicked,&dialog,fn);};
    addButton(T("+ PNG","+ PNG"),[&]{
        const auto paths=QFileDialog::getOpenFileNames(&dialog,T("Добавить кадры PNG","Add PNG frames"),{},"PNG (*.png)");
        const size_t count=entries.size()+size_t(paths.size());
        if(count>maxAnimationFrames||uint64_t(model.width)*model.height*4*count>maxAnimationBytes){QMessageBox::warning(&dialog,"PNG",T("Максимум 180 кадров и 256 MiB текстур на анимацию.","Maximum 180 frames and 256 MiB textures per animation."));return;}
        for(const auto &path:paths)entries.push_back({{},path,.12});
        refresh(int(entries.size())-1);
    });
    auto move=[&](int delta){int row=list->currentRow(),next=row+delta;if(row<0||next<0||next>=int(entries.size()))return;std::swap(entries[size_t(row)],entries[size_t(next)]);refresh(next);};
    addButton(T("Вверх","Up"),[&]{move(-1);});addButton(T("Вниз","Down"),[&]{move(1);});
    addButton(T("Удалить","Remove"),[&]{int row=list->currentRow();if(row<0)return;entries.erase(entries.begin()+row);refresh(row);});
    auto *buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);root->addWidget(buttons);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    std::optional<Animation> result;
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,[&]{
        if(uint64_t(model.width)*model.height*4*entries.size()>maxAnimationBytes){QMessageBox::warning(&dialog,"PNG",T("Уменьшите размер источника или число кадров.","Reduce source size or frame count."));return;}
        if(entries.empty()){QMessageBox::warning(&dialog,"PNG",T("Добавьте хотя бы один кадр.","Add at least one frame."));return;}
        Animation clip;std::vector<std::string> imported;
        for(const auto &e:entries){
            auto file=e.file;
            if(!e.external.isEmpty()){file=store.importPng(model,e.external);if(!file.empty())imported.push_back(file);}
            if(file.empty()){
                for(const auto &f:imported)QFile::remove(store.imagePath(model,f));
                QMessageBox::warning(&dialog,"PNG",T("Не удалось прочитать кадр.","Cannot read frame."));return;
            }
            clip.push_back({file,e.seconds});
        }
        result=std::move(clip);dialog.accept();
    });
    refresh(0);dialog.exec();return result;
}
}
