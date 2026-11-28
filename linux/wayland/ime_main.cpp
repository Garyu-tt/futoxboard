// FutoXBoard non-commercial research port. See LICENSE.md.
// Experimental touch-only input panel. No persistence, prediction or key grabs.
#include "connection.h"
#include "shm_frame.h"
#include "touch.h"
#include <QGuiApplication>
#include <QFile>
#include <QJsonDocument>
#include <QByteArray>
#include <cstdio>
#include <cstdlib>
#include <csignal>
#include <limits>
#include <sys/socket.h>

namespace {
volatile std::sig_atomic_t stopping=0;
void stop(int) {stopping=1;}
class Sink {
    fxb::Connection &connection_;
    std::optional<fxb::InputTicket> pressed_;
public:
    bool visible=false, shifted=false, dirty=true;
    explicit Sink(fxb::Connection &c):connection_(c){}
    bool press() {
        pressed_=visible && !dirty?connection_.ticket():std::nullopt;
        return pressed_.has_value();
    }
    void cancel(){pressed_.reset();}
    bool release(std::string_view text){
        const auto t=pressed_;cancel();
        if(!visible || dirty || !t || !connection_.commit(*t,text)) return false;
        if(shifted){shifted=false;dirty=true;}
        return true;
    }
    bool shift(){
        const auto t=pressed_;cancel();
        const auto now=connection_.ticket();
        if(!visible || dirty || !t || !now ||
           t->generation!=now->generation || t->revision!=now->revision ||
           t->serial!=now->serial) return false;
        shifted=!shifted;dirty=true;return true;
    }
};
}
int main(int argc,char **argv) {
    // Qt is used solely as a CPU rasterizer. Only libwayland owns the
    // compositor-provided input method connection.
    const auto socket=qgetenv("WAYLAND_SOCKET");
    qunsetenv("WAYLAND_SOCKET");
    qputenv("QT_QPA_PLATFORM","offscreen");
    QGuiApplication app(argc,argv);
    const auto args=app.arguments();
    if(args.size()!=3) {
        std::fprintf(stderr,"Usage: futoxboard-ime preview.json en_US|ru|uk|lt\n");
        return 2;
    }
    const QString locale=args.at(2);
    if(locale!="en_US" && locale!="ru" && locale!="uk" && locale!="lt")return 2;
    QFile file(args.at(1));
    if(!file.open(QIODevice::ReadOnly) || file.size()>4*1024*1024)return 2;
    const auto doc=QJsonDocument::fromJson(file.readAll());
    const auto layout=doc.object().value(locale).toObject();
    constexpr int width=720,height=300; // provisional surface-local dimensions
    fxb::Raster raster;
    if(!raster.render(layout,width,height))return 2;
    bool valid=false;
    const int fd=socket.toInt(&valid);
    int type=0; socklen_t len=sizeof(type);
    if(!valid || fd<3 || getsockopt(fd,SOL_SOCKET,SO_TYPE,&type,&len)<0 ||
       type!=SOCK_STREAM) {
        std::fprintf(stderr,"No inherited compositor socket; refusing fallback.\n");
        return 3;
    }
    fxb::Connection connection;
    alarm(10); // bound startup handshake, not the input loop
    if(!connection.connectFd(fd) || !connection.createPanel() || !connection.sharedMemory())return 4;
    alarm(0);
    fxb::ShmFrames frames;
    if(!frames.init(connection.sharedMemory(),width,height))return 4;
    Sink sink(connection);
    std::unique_ptr<fxb::Touch<Sink>> touch;
    std::optional<uint64_t> generation;
    std::signal(SIGINT,stop);std::signal(SIGTERM,stop);
    while(!stopping && connection.ready()) {
        auto *seat=connection.touchSeat();
        if(!seat)touch.reset();
        else if(!touch) {
            touch=std::make_unique<fxb::Touch<Sink>>(seat,connection.panel()->surface(),raster,sink);
            if(!touch->ready())return 5;
        }
        const auto ticket=connection.ticket();
        if(!ticket || !touch) {
            if(sink.visible){
                sink.visible=false;sink.cancel();
                if(touch)touch->cancel();
                connection.panel()->hide();
            }
            generation.reset();sink.shifted=false;sink.dirty=true;
        } else {
            if(!generation || *generation!=ticket->generation) {
                touch->cancel();sink.shifted=false;sink.dirty=true;
                generation=ticket->generation;
            }
            if(sink.dirty || !sink.visible) {
                fxb::Raster next;
                if(!next.render(layout,width,height,sink.shifted))return 5;
                if(frames.present(*connection.panel(),next.image())) {
                    raster=std::move(next);sink.dirty=false;sink.visible=true;
                }
            }
        }
        if(!connection.pump(50))break;
    }
    touch.reset();sink.cancel();
    if(connection.ready() && sink.visible) {
        connection.panel()->hide();
        connection.pump(0);
    }
    return stopping?0:6;
}
