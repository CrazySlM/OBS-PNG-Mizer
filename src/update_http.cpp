// SPDX-License-Identifier: GPL-2.0-or-later
#include "update_http.hpp"
#include "releases.hpp"
#include <QJsonDocument>
#include <QElapsedTimer>
#include <qt_windows.h>
#include <winhttp.h>
#include <memory>

namespace mizer {
namespace {
using Handle=std::unique_ptr<void,decltype(&WinHttpCloseHandle)>;
UpdateResult failure(DWORD code=GetLastError()){
    return {{},QStringLiteral("WinHTTP %1").arg(code)};
}
UpdateResult query(bool stable){
    QElapsedTimer clock;clock.start();
    Handle session(WinHttpOpen(L"OBS-PNG-Mizer/" MIZER_VERSION,WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
        WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0),WinHttpCloseHandle);
    if(!session||!WinHttpSetTimeouts(session.get(),3000,4000,4000,5000))return failure();
    Handle host(WinHttpConnect(session.get(),stable?L"github.com":L"api.github.com",INTERNET_DEFAULT_HTTPS_PORT,0),WinHttpCloseHandle);
    if(!host)return failure();
    auto path=stable?L"/CrazySlM/OBS-PNG-Mizer/releases/latest":L"/repos/CrazySlM/OBS-PNG-Mizer/releases?per_page=30";
    Handle request(WinHttpOpenRequest(host.get(),L"GET",path,nullptr,WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE|WINHTTP_FLAG_REFRESH),WinHttpCloseHandle);
    if(!request)return failure();
    // Only read a redirect target as version metadata. Never follow it or download binaries.
    DWORD policy=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    if(!WinHttpSetOption(request.get(),WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof(policy))||
       !WinHttpSendRequest(request.get(),WINHTTP_NO_ADDITIONAL_HEADERS,0,nullptr,0,0,0)||
       !WinHttpReceiveResponse(request.get(),nullptr))return failure();
    DWORD status=0,size=sizeof(status);
    if(!WinHttpQueryHeaders(request.get(),WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
        nullptr,&status,&size,nullptr))return failure();
    if(stable&&status>=300&&status<400){
        wchar_t dest[512]={};size=sizeof(dest);
        if(!WinHttpQueryHeaders(request.get(),WINHTTP_QUERY_LOCATION,nullptr,dest,&size,nullptr))return failure();
        auto list=stableRedirect(QString::fromWCharArray(dest));
        if(!list.isEmpty())return {list,{},true};
        return {{},"GitHub Location"};
    }
    if(stable||status!=200)return {{},QStringLiteral("HTTP %1").arg(status)};
    QByteArray body;
    for(;;){
        char chunk[16384];DWORD count=0;
        if(clock.elapsed()>12000)return failure(ERROR_WINHTTP_TIMEOUT);
        if(!WinHttpReadData(request.get(),chunk,sizeof(chunk),&count))return failure();
        if(!count)break;
        if(body.size()+count>4*1024*1024)return {{},"GitHub > 4 MB"};
        body.append(chunk,int(count));
    }
    auto list=releaseList(QJsonDocument::fromJson(body).array());
    if(list.isEmpty())return {{},"GitHub JSON"};
    return {list,{}};
}
}
UpdateResult fetchReleases(bool stableOnly){
    if(stableOnly)return query(true);
    auto api=query(false);
    if(!api.releases.isEmpty())return api;
    auto fallback=query(true);
    fallback.error="api.github.com: "+api.error+(fallback.error.isEmpty()?QString():" / github.com: "+fallback.error);
    return fallback;
}
}
