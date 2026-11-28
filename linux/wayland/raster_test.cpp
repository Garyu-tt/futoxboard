// FutoXBoard non-commercial research port. See LICENSE.md.
#include "raster.h"
#include <QGuiApplication>
#include <QFile>
#include <QJsonDocument>
#include <cstdio>
#define CHECK(x) do {if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);return 1;}}while(0)
int main(int argc,char **argv) {
    QGuiApplication app(argc,argv);
    CHECK(argc==2);
    QFile f(QString::fromLocal8Bit(argv[1]));CHECK(f.open(QIODevice::ReadOnly));
    const auto doc=QJsonDocument::fromJson(f.readAll());CHECK(doc.isObject());
    fxb::Raster raster;
    for(const auto &locale:{"en_US","ru","uk","lt"}) {
        const auto layout=doc.object().value(QLatin1String(locale)).toObject();
        CHECK(raster.render(layout,720,300));
        CHECK(raster.image().size()==QSize(720,300));
        CHECK(!raster.keys().isEmpty() && !raster.hit(QPoint(-1,0)));
        CHECK(!raster.hit(QPoint(0,0)));
        int enabled=0;
        for(const auto &k:raster.keys()) {
            CHECK(raster.image().rect().contains(k.rect));
            const auto hit=raster.hit(k.rect.center());
            CHECK(bool(hit)==k.enabled);
            if(hit) {CHECK(hit->label==k.label);++enabled;}
            if(k.action=="$delete") CHECK(!k.enabled);
        }
        CHECK(enabled>=20);
    }
    const auto uk=doc.object().value("uk").toObject();
    CHECK(raster.render(uk,720,300,true));
    bool found=false;
    for(const auto &k:raster.keys()) if(k.text==QStringLiteral("Ї")) found=k.enabled;
    CHECK(found);
    CHECK(!raster.render(uk,9000,300));
    CHECK(raster.image().isNull() && raster.keys().isEmpty());
    std::puts("FUTO layout CPU raster and hit test PASS");
    return 0;
}
