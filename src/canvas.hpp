// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QImage>
#include <QPainter>
namespace mizer {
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
