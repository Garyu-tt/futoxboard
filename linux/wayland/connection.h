// FutoXBoard non-commercial research port; see LICENSE.md.
// Connect only to the inherited compositor-provided socket. No fallback to
// WAYLAND_DISPLAY, global input injection, or compositor configuration edits.
#pragma once
#include "client.h"
#include "panel.h"
#include <memory>
#include <cstring>
#include <cerrno>
#include <poll.h>

namespace fxb {
class Connection {
    wl_display *display_=nullptr;
    wl_registry *registry_=nullptr;
    wl_compositor *compositor_=nullptr;
    zwp_input_panel_v1 *inputPanel_=nullptr;
    wl_output *output_=nullptr;
    wl_shm *shm_=nullptr;
    wl_seat *seat_=nullptr;
    uint32_t seatName_=0, capabilities_=0;
    uint32_t shmName_=0;
    std::unique_ptr<Client> client_;
    std::unique_ptr<Panel> panel_;
    uint32_t methodName_=0, panelName_=0, compositorName_=0, outputName_=0;
    bool failed_=false;
    static void global(void *data,wl_registry *r,uint32_t name,const char *iface,uint32_t version) {
        auto &s=*static_cast<Connection*>(data);
        if(s.failed_ || version<1) return;
        try {
            if(!s.client_ && std::strcmp(iface,"zwp_input_method_v1")==0) {
                auto *p=static_cast<zwp_input_method_v1*>(wl_registry_bind(r,name,&zwp_input_method_v1_interface,1));
                if(!p) {s.failed_=true;return;}
                try {s.client_=std::make_unique<Client>(p);}
                catch (...) {zwp_input_method_v1_destroy(p);throw;}
                s.methodName_=name;
                if(!s.client_->ready()) s.failed_=true;
            } else if(!s.inputPanel_ && std::strcmp(iface,"zwp_input_panel_v1")==0) {
                s.inputPanel_=static_cast<zwp_input_panel_v1*>(wl_registry_bind(r,name,&zwp_input_panel_v1_interface,1));
                s.panelName_=name;
                if(!s.inputPanel_) s.failed_=true;
            } else if(!s.compositor_ && std::strcmp(iface,"wl_compositor")==0) {
                s.compositor_=static_cast<wl_compositor*>(wl_registry_bind(r,name,&wl_compositor_interface,1));
                s.compositorName_=name;
                if(!s.compositor_) s.failed_=true;
            } else if(!s.seat_ && std::strcmp(iface,"wl_seat")==0) {
                s.seat_=static_cast<wl_seat*>(wl_registry_bind(r,name,&wl_seat_interface,1));
                s.seatName_=name;
                if(!s.seat_ || wl_seat_add_listener(s.seat_,&seatListener_,&s)!=0) s.failed_=true;
            } else if(!s.shm_ && std::strcmp(iface,"wl_shm")==0) {
                s.shm_=static_cast<wl_shm*>(wl_registry_bind(r,name,&wl_shm_interface,1));
                s.shmName_=name;
                if(!s.shm_ || wl_shm_add_listener(s.shm_,&shmListener_,&s)!=0) s.failed_=true;
            } else if(!s.output_ && std::strcmp(iface,"wl_output")==0) {
                s.output_=static_cast<wl_output*>(wl_registry_bind(r,name,&wl_output_interface,1));
                s.outputName_=name;
                if(!s.output_ || wl_output_add_listener(s.output_,&outputListener_,&s)!=0) s.failed_=true;
            }
        } catch (...) {s.failed_=true;}
    }
    static void capabilities(void *data,wl_seat*,uint32_t caps) {
        static_cast<Connection*>(data)->capabilities_=caps;
    }
    static void seatLabel(void*,wl_seat*,const char*) {}
    inline static const wl_seat_listener seatListener_{capabilities,seatLabel};
    static void format(void*,wl_shm*,uint32_t) {}
    inline static const wl_shm_listener shmListener_{format};
    static void geometry(void*,wl_output*,int32_t,int32_t,int32_t,int32_t,int32_t,const char*,const char*,int32_t) {}
    static void mode(void*,wl_output*,uint32_t,int32_t,int32_t,int32_t) {}
    static void done(void*,wl_output*) {}
    static void scale(void*,wl_output*,int32_t) {}
    static void outputName(void*,wl_output*,const char*) {}
    static void description(void*,wl_output*,const char*) {}
    inline static const wl_output_listener outputListener_{geometry,mode,done,scale,outputName,description};
    static void removed(void *data,wl_registry*,uint32_t name) {
        auto &s=*static_cast<Connection*>(data);
        if(name==s.methodName_ || name==s.panelName_ ||
           name==s.compositorName_ || name==s.outputName_ || name==s.shmName_ || name==s.seatName_) s.failed_=true;
    }
    inline static const wl_registry_listener listener_{global,removed};
public:
    Connection()=default;
    Connection(const Connection&)=delete;
    Connection& operator=(const Connection&)=delete;
    ~Connection() {
        panel_.reset();client_.reset();
        if(seat_) wl_seat_destroy(seat_);
        if(shm_) wl_shm_destroy(shm_);
        if(output_) wl_output_destroy(output_);
        if(inputPanel_) zwp_input_panel_v1_destroy(inputPanel_);
        if(compositor_) wl_compositor_destroy(compositor_);
        if(registry_) wl_registry_destroy(registry_);
        if(display_) wl_display_disconnect(display_);
    }
    // Consumes fd via libwayland, including connection failure. One shot.
    // Initial roundtrips may block; caller uses a bounded startup watchdog.
    bool connectFd(int fd) {
        if(display_ || failed_ || fd<0) return false;
        display_=wl_display_connect_to_fd(fd);
        if(!display_) {failed_=true;return false;}
        registry_=wl_display_get_registry(display_);
        if(!registry_ || wl_registry_add_listener(registry_,&listener_,this)!=0 ||
           wl_display_roundtrip(display_)<0 || wl_display_roundtrip(display_)<0 || !client_) {
            failed_=true;return false;
        }
        return ready();
    }
    bool ready() const {return !failed_ && display_ && client_ && client_->ready() && !wl_display_get_error(display_);}
    bool roundtrip() {
        if(!ready()) return false;
        if(wl_display_roundtrip(display_)<0) failed_=true;
        return ready();
    }
    bool createPanel() {
        if(!ready() || !compositor_ || !inputPanel_ || !output_ || panel_) return false;
        panel_=std::make_unique<Panel>(compositor_,inputPanel_,output_);
        if(!panel_->ready()) {panel_.reset();return false;}
        return true;
    }
    // Borrowed proxies; callers must destroy frame buffers before Connection.
    wl_seat *touchSeat() const {
        return ready() && (capabilities_ & WL_SEAT_CAPABILITY_TOUCH)?seat_:nullptr;
    }
    // Single-threaded dispatch with bounded wait; no blocking roundtrip in UI loop.
    bool pump(int timeoutMs) {
        if(!ready()) return false;
        while(wl_display_prepare_read(display_)!=0) {
            if(wl_display_dispatch_pending(display_)<0) {failed_=true;return false;}
        }
        const int flush=wl_display_flush(display_);
        if(flush<0 && errno!=EAGAIN) {
            wl_display_cancel_read(display_);failed_=true;return false;
        }
        pollfd p{wl_display_get_fd(display_),short(POLLIN | (flush<0?POLLOUT:0)),0};
        const int n=poll(&p,1,timeoutMs);
        if(n>0 && (p.revents&POLLIN)) {
            if(wl_display_read_events(display_)<0) {failed_=true;return false;}
        } else wl_display_cancel_read(display_);
        if((n<0 && errno!=EINTR) || (n>0 && (p.revents&(POLLERR|POLLHUP|POLLNVAL)))) {
            failed_=true;return false;
        }
        if(wl_display_dispatch_pending(display_)<0) {failed_=true;return false;}
        return ready();
    }
    wl_shm *sharedMemory() const {return ready()?shm_:nullptr;}
    Panel *panel() const {return ready()?panel_.get():nullptr;}
    std::optional<InputTicket> ticket() const {return ready()?client_->ticket():std::nullopt;}
    bool commit(const InputTicket &t,std::string_view text,bool candidate=false) {
        return ready() && client_->commit(t,text,candidate);
    }
    bool canPredict(const InputTicket &t) const {return ready() && client_->canPredict(t);}
};
}
