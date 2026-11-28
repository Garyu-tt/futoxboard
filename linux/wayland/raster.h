// FutoXBoard non-commercial research port. See LICENSE.md.
// CPU raster renderer for a role-owned Wayland surface, not a QWindow.
#pragma once
#include <QImage>
#include <QPainter>
#include <QFont>
#include <QJsonObject>
#include <QJsonArray>
#include <QVector>
#include <QRect>
#include <optional>

namespace fxb {
struct RasterKey {
    QRect rect;
    QString label, text, action;
    bool enabled=false;
};
class Raster {
    QVector<RasterKey> keys_;
    QImage image_;
public:
    bool render(const QJsonObject &layout,int width,int height,bool shifted=false) {
        keys_.clear();
        image_=QImage();
        if(width<160 || width>4096 || height<100 || height>2048) return false;
        const auto rows=layout.value("rows").toArray();
        if(rows.empty() || rows.size()>11 || height/rows.size()<16) return false;
        QVector<RasterKey> next;
        for(int y=0;y<rows.size();++y) {
            const auto row=rows.at(y).toObject().value("keys").toArray();
            if(row.empty() || row.size()>42 || width/row.size()<12) return false;
            for(int x=0;x<row.size();++x) {
                auto obj=row.at(x).toObject();
                if(obj.isEmpty()) return false;
                const auto action=obj.value("action").toString();
                bool enabled=obj.value("enabled").toBool();
                // Only literal characters and space/shift are usable by
                // the system transport at this stage. Delete needs a separate
                // compositor-approved deletion contract.
                if(!action.isEmpty() && action!="$space" && action!="$shift") enabled=false;
                if(shifted && action.isEmpty() && obj.value("shifted").isObject())
                    obj=obj.value("shifted").toObject();
                auto label=obj.value("label").toString();
                auto text=obj.value("text").toString();
                if(shifted && action.isEmpty() && !row.at(x).toObject().value("shifted").isObject()) {
                    label=label.toUpper();text=text.toUpper();
                }
                if(label.isEmpty() || label.size()>64 || text.size()>64) return false;
                enabled=enabled && obj.value("enabled").toBool() &&
                    (!text.isEmpty() || action=="$space" || action=="$shift");
                int left=x*width/row.size(), right=(x+1)*width/row.size();
                int top=y*height/rows.size(), bottom=(y+1)*height/rows.size();
                next.push_back({QRect(left+2,top+2,right-left-4,bottom-top-4),
                    label,text,action,enabled});
            }
        }
        QImage frame(width,height,QImage::Format_ARGB32_Premultiplied);
        if(frame.isNull()) return false;
        frame.fill(QColor("#20242b"));
        QPainter p(&frame);
        p.setRenderHint(QPainter::Antialiasing);
        QFont font; font.setPixelSize(qBound(10,height/int(rows.size())/3,32)); p.setFont(font);
        for(const auto &k:next) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(k.enabled?"#48576a":"#30343b"));
            p.drawRoundedRect(k.rect,5,5);
            p.setPen(QColor(k.enabled?"#ffffff":"#9099a4"));
            p.drawText(k.rect,Qt::AlignCenter,k.label);
        }
        p.end();
        keys_=std::move(next);image_=std::move(frame);
        return true;
    }
    const QImage& image() const {return image_;}
    const QVector<RasterKey>& keys() const {return keys_;}
    std::optional<RasterKey> hit(QPoint point) const {
        for(const auto &key:keys_)
            if(key.enabled && key.rect.contains(point)) return key;
        return std::nullopt;
    }
};
}
