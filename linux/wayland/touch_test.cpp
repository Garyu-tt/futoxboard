// FutoXBoard non-commercial research port. See LICENSE.md.
#include "touch.h"
#include <QGuiApplication>
#include <QFile>
#include <QJsonDocument>
#include <cstdio>
#include <string>
#define CHECK(x) do {if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);return 1;}}while(0)
struct Sink {
    bool armed=false;
    unsigned generation=1,captured=0,shifts=0;
    std::string result;
    bool press(){armed=true;captured=generation;return true;}
    void cancel(){armed=false;}
    bool release(std::string_view text){
        bool valid=armed && captured==generation;
        cancel();if(valid)result.append(text);return valid;
    }
    bool shift(){bool valid=armed && captured==generation;cancel();if(valid)++shifts;return valid;}
};
int main(int argc,char **argv){
    QGuiApplication app(argc,argv);
    CHECK(argc==2);
    QFile file(QString::fromLocal8Bit(argv[1]));CHECK(file.open(QIODevice::ReadOnly));
    auto layouts=QJsonDocument::fromJson(file.readAll()).object();
    fxb::Raster raster;Sink sink;
    CHECK(raster.render(layouts.value("uk").toObject(),720,300));
    QPoint yi,space,shift;bool a=false,b=false,c=false;
    for(const auto &k:raster.keys()){
        if(k.enabled && k.text==QStringLiteral("ї")){yi=k.rect.center();a=true;}
        if(k.enabled && k.action=="$space"){space=k.rect.center();b=true;}
        if(k.enabled && k.action=="$shift"){shift=k.rect.center();c=true;}
    }
    CHECK(a && b && c);
    fxb::Tap<Sink> tap(raster,sink);
    CHECK(tap.down(1,yi) && tap.up(1) && sink.result=="ї");
    CHECK(!tap.up(1));
    CHECK(tap.down(2,yi));tap.motion(2,QPoint(-20,-20));
    CHECK(!tap.up(2) && sink.result=="ї");
    CHECK(tap.down(3,yi));tap.cancel();CHECK(!tap.up(3));
    CHECK(tap.down(4,yi));CHECK(!tap.down(5,yi));CHECK(!tap.up(4));
    CHECK(!tap.down(6,yi));CHECK(!tap.up(5));CHECK(!tap.up(6));
    CHECK(tap.down(7,yi));++sink.generation;CHECK(!tap.up(7));
    CHECK(tap.down(8,space) && tap.up(8) && sink.result=="ї ");
    CHECK(tap.down(9,shift) && tap.up(9) && sink.shifts==1);
    CHECK(!tap.down(10,QPoint(0,0)));CHECK(!tap.up(10));
    fxb::Touch<Sink> absent(nullptr,nullptr,raster,sink);CHECK(!absent.ready());
    std::puts("Wayland touch tap lifecycle PASS (synthetic events)");
}
