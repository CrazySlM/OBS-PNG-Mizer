// SPDX-License-Identifier: GPL-2.0-or-later
#include "../src/update_http.hpp"
#include "../src/releases.hpp"
#include <QCoreApplication>
#include <iostream>
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    const QString installed=argc>1?QString::fromLatin1(argv[1]):QStringLiteral("2.0.0");
    bool success=false;
    for(bool fallback:{false,true}){
        auto result=mizer::fetchReleases(fallback);
        auto tag=mizer::updateTag(result.releases,false,installed);
        std::cout<<(fallback?"Direct stable":"Automatic")<<" -> "<<tag.toStdString()<<" "<<result.error.toStdString()<<std::endl;
        if(!fallback)success=!tag.isEmpty()&&(argc<3||tag==QString::fromLatin1(argv[2]));
        if(argc>=3&&!mizer::updateTag(result.releases,false,MIZER_VERSION).isEmpty())return 2;
    }
    return success?0:1;
}
