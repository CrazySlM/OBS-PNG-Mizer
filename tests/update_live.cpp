// SPDX-License-Identifier: GPL-2.0-or-later
#include "../src/update_http.hpp"
#include "../src/releases.hpp"
#include <QCoreApplication>
#include <iostream>
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    bool success=false;
    for(bool fallback:{false,true}){
        auto result=mizer::fetchReleases(fallback);
        auto tag=mizer::updateTag(result.releases,false,"2.0.0");
        std::cout<<(fallback?"Direct stable":"Automatic")<<" -> "<<tag.toStdString()<<" "<<result.error.toStdString()<<std::endl;
        if(!fallback)success=!tag.isEmpty();
    }
    return success?0:1;
}
