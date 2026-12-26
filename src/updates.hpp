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
#include <QNetworkAccessManager>
#include <QNetworkReply>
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
    QNetworkAccessManager *network=nullptr;
    QString candidate,dismissed;
    QTimer timer;
    static constexpr int limit=4*1024*1024;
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
            skipped&&!manual?T("Уведомление скрыто","Notification hidden"):QString());
    }
    void schedule(){
        timer.stop();
        if(!automatic->isChecked())return;
        const auto now=QDateTime::currentSecsSinceEpoch();
        const auto previous=prefs.value("attempt").toLongLong();
        timer.start(updateDue(now,previous)?5000:int((86400-(now-previous))*1000));
    }
    void request(bool manual){
        if(!check->isEnabled())return;
        if(!manual&&!automatic->isChecked())return;
        prefs.setValue("attempt",QDateTime::currentSecsSinceEpoch());prefs.sync();schedule();
        check->setEnabled(false);status->setText(T("Проверка…","Checking…"));
        if(!network)network=new QNetworkAccessManager(this);
        QNetworkRequest req(QUrl("https://api.github.com/repos/CrazySlM/OBS-PNG-Mizer/releases?per_page=30"));
        req.setRawHeader("User-Agent","OBS-PNG-Mizer/" MIZER_VERSION);
        req.setRawHeader("Accept","application/vnd.github+json");
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
        req.setTransferTimeout(10000);
        auto *reply=network->get(req);
        QTimer::singleShot(15000,reply,[reply]{if(reply->isRunning())reply->abort();});
        connect(reply,&QIODevice::readyRead,reply,[reply]{if(reply->bytesAvailable()>limit)reply->abort();});
        connect(reply,&QNetworkReply::finished,this,[this,reply,manual]{
            reply->deleteLater();check->setEnabled(true);
            if(!manual&&!automatic->isChecked()){status->clear();return;}
            QJsonDocument data;
            if(reply->error()==QNetworkReply::NoError&&reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()==200&&reply->bytesAvailable()<=limit)
                data=QJsonDocument::fromJson(reply->readAll());
            QJsonArray releases;
            for(const auto &entry:data.array()){
                auto o=entry.toObject();
                if(!ReleaseTag::parse(o.value("tag_name").toString()).tag.isEmpty())
                    releases.append(QJsonObject{{"tag_name",o.value("tag_name")},{"draft",o.value("draft")},{"prerelease",o.value("prerelease")}});
            }
            if(releases.isEmpty()){status->setText(T("Проверка недоступна","Check unavailable"));return;}
            prefs.setValue("releases",QJsonDocument(releases).toJson(QJsonDocument::Compact));
            prefs.setValue("success",QDateTime::currentSecsSinceEpoch());display(manual);
        });
    }
public:
    Updates(const QString &root,QVBoxLayout *editor,QVBoxLayout *general):
        QGroupBox(T("Обновления","Updates")),prefs(root+"/updates.ini",QSettings::IniFormat){
        general->addWidget(this);
        auto *layout=new QVBoxLayout(this);
        layout->addWidget(new QLabel("OBS-PNG-Mizer " MIZER_VERSION));
        automatic=new QCheckBox(T("Проверять на GitHub раз в сутки","Check GitHub daily"));
        previews=new QCheckBox(T("Включая предварительные версии","Include pre-releases"));
        automatic->setChecked(prefs.value("auto",true).toBool());
        previews->setChecked(prefs.value("preview",false).toBool());
        layout->addWidget(automatic);layout->addWidget(previews);
        last=new QLabel;layout->addWidget(last);
        auto *row=new QHBoxLayout;layout->addLayout(row);
        check=new QPushButton(T("Проверить обновления","Check for updates"));row->addWidget(check);
        status=new QLabel;row->addWidget(status);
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
        connect(automatic,&QCheckBox::toggled,this,[this](bool on){prefs.setValue("auto",on);schedule();});
        timer.setSingleShot(true);
        connect(&timer,&QTimer::timeout,this,[this]{request(false);});
        display();
#ifndef MIZER_CAPTURE
        schedule();
#endif
    }
};
}
