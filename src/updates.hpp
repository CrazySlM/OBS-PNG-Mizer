// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "i18n.hpp"
#include "releases.hpp"
#include <QCheckBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QGroupBox>
#include <QJsonDocument>
#include <QLabel>
#include <QLocale>
#include "update_http.hpp"
#include <future>
#include <chrono>
#include <QPushButton>
#include <QSettings>
#include <QTimer>
#include <QVBoxLayout>

namespace mizer {
class Updates final:public QGroupBox {
    QSettings prefs;
    QCheckBox *automatic,*previews;
    QPushButton *check;
    QWidget *banner;
    QLabel *status,*last,*notice;
    std::future<UpdateResult> pending;
    QString candidate,dismissed;
    QTimer timer;
    bool manualRequest=false;
    void display(bool manual=false){
        const auto stamp=prefs.value("success").toLongLong();
        last->setText(T("Последняя проверка: ","Last checked: ")+(stamp?
            QLocale().toString(QDateTime::fromSecsSinceEpoch(stamp),QLocale::ShortFormat):T("ещё не было","never")));
        const auto list=QJsonDocument::fromJson(prefs.value("releases").toByteArray()).array();
        candidate=updateTag(list,previews->isChecked(),MIZER_VERSION);
        const bool skipped=candidate==prefs.value("skip").toString()||candidate==dismissed;
        banner->setVisible(!candidate.isEmpty()&&(manual||!skipped));
        notice->setText(T("Доступна версия ","Update available ")+candidate);
        status->setText(!stamp?QString():candidate.isEmpty()?T("Обновлений нет","Up to date"):
            skipped&&!manual?T("Уведомление скрыто","Notification hidden"):T("Доступна версия ","Update available ")+candidate);
        if(stamp&&prefs.value("stableOnly").toBool())
            status->setText(status->text()+T(" · проверены только стабильные релизы"," · stable releases only"));
    }
    void request(bool manual){
        if(pending.valid()||(!manual&&!automatic->isChecked()))return;
        manualRequest=manual;
        check->setEnabled(false);status->setText(T("Проверка…","Checking…"));
#ifdef Q_OS_WIN
        try{
            pending=std::async(std::launch::async,[]{return fetchReleases();});
            timer.start(100);
        }catch(...){finish({{},"WinHTTP / worker"});}
#else
        finish({{},"Windows only"});
#endif
    }
    void finish(UpdateResult result){
        timer.stop();check->setEnabled(true);
        if(!manualRequest&&!automatic->isChecked()){display();return;}
        if(result.releases.isEmpty()){
            status->setText(T("Сбой проверки · ","Check failed · ")+result.error);
            return;
        }
        prefs.setValue("releases",QJsonDocument(result.releases).toJson(QJsonDocument::Compact));
        prefs.setValue("success",QDateTime::currentSecsSinceEpoch());
        prefs.setValue("stableOnly",result.stableOnly);
        prefs.sync();display(manualRequest);
    }
public:
    Updates(const QString &root,QVBoxLayout *editor,QVBoxLayout *general):
        QGroupBox(T("Обновления","Updates")),prefs(root+"/updates.ini",QSettings::IniFormat){
        general->addWidget(this);
        auto *layout=new QVBoxLayout(this);
        layout->addWidget(new QLabel("OBS-PNG-Mizer " MIZER_VERSION));
        automatic=new QCheckBox(T("Проверять при запуске OBS","Check when OBS starts"));
        previews=new QCheckBox(T("Включая предварительные версии","Include pre-releases"));
        automatic->setChecked(prefs.value("auto",true).toBool());
        previews->setChecked(prefs.value("preview",false).toBool());
        layout->addWidget(automatic);layout->addWidget(previews);
        last=new QLabel;layout->addWidget(last);
        auto *row=new QHBoxLayout;layout->addLayout(row);
        check=new QPushButton(T("Проверить обновления","Check for updates"));row->addWidget(check);
        status=new QLabel;status->setWordWrap(true);layout->addWidget(status);
        auto *all=new QPushButton(T("Все релизы","All releases"));row->addWidget(all);
        connect(all,&QPushButton::clicked,this,[]{
            QDesktopServices::openUrl(QUrl("https://github.com/CrazySlM/OBS-PNG-Mizer/releases"));
        });
        banner=new QWidget;editor->insertWidget(1,banner);
        auto *bar=new QHBoxLayout(banner);bar->setContentsMargins(0,0,0,0);
        notice=new QLabel;bar->addWidget(notice,1);
        auto *open=new QPushButton(T("Открыть релиз","Open release"));bar->addWidget(open);
        auto *skip=new QPushButton(T("Пропустить версию","Skip version"));bar->addWidget(skip);
        auto *close=new QPushButton(T("Закрыть","Dismiss"));bar->addWidget(close);
        connect(open,&QPushButton::clicked,this,[this]{
            if(!candidate.isEmpty())QDesktopServices::openUrl(QUrl("https://github.com/CrazySlM/OBS-PNG-Mizer/releases/tag/"+candidate));
        });
        connect(skip,&QPushButton::clicked,this,[this]{prefs.setValue("skip",candidate);display();});
        connect(close,&QPushButton::clicked,this,[this]{dismissed=candidate;display();});
        connect(check,&QPushButton::clicked,this,[this]{request(true);});
        connect(previews,&QCheckBox::toggled,this,[this](bool on){prefs.setValue("preview",on);display();});
        connect(automatic,&QCheckBox::toggled,this,[this](bool on){prefs.setValue("auto",on);});
        connect(&timer,&QTimer::timeout,this,[this]{
            if(pending.valid()&&pending.wait_for(std::chrono::seconds(0))==std::future_status::ready){
                try{finish(pending.get());}catch(...){finish({{},"WinHTTP / worker"});}
            }
        });
        display();
#ifndef MIZER_CAPTURE
        QTimer::singleShot(1500,this,[this]{if(!manualRequest)request(false);});
#endif
    }
};
}
