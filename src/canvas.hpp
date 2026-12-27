// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QImage>
#include <QPainter>
namespace mizer {
// RGBA8888. Keep one transparent texel at edges for bilinear filtering.
inline QRect textureBounds(const QImage &img){
    if(img.isNull())return {};
    int x0=img.width(),y0=img.height(),x1=-1,y1=-1;
    for(int y=0;y<img.height();++y){
        auto *row=img.constScanLine(y);
        int left=0,right=img.width()-1;
        while(left<=right&&!row[left*4+3])++left;
        if(left>right)continue;
        while(right>left&&!row[right*4+3])--right;
        x0=std::min(x0,left);x1=std::max(x1,right);y0=std::min(y0,y);y1=y;
    }
    if(x1<0)return QRect(0,0,1,1);
    return QRect(QPoint(x0,y0),QPoint(x1,y1)).adjusted(-1,-1,1,1).intersected(img.rect());
}
// Размеры задаёт модель. PNG любого формата вписывается без деформации,
// а нижняя центральная точка остаётся стабильной между спрайтами.
inline QImage fitCanvas(const QImage &image,int width,int height){
    if(image.isNull())return {};
    if(image.size()==QSize(width,height))return image.convertToFormat(QImage::Format_RGBA8888_Premultiplied);
    QImage canvas(width,height,QImage::Format_RGBA8888_Premultiplied);
    if(canvas.isNull())return {};
    canvas.fill(Qt::transparent);
    const auto scaled=image.scaled(width,height,Qt::KeepAspectRatio,Qt::SmoothTransformation);
    if(scaled.isNull())return {};
    QPainter painter(&canvas);
    painter.drawImage((width-scaled.width())/2,height-scaled.height(),scaled);
    painter.end();
    return canvas;
}
}
