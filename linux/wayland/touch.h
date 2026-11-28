// FutoXBoard non-commercial research port. See LICENSE.md.
// Caller owns seat and surface; destroy adapter before either is destroyed.
#pragma once
#include "tap.h"
#include "input-method-client.h"

namespace fxb {
template<class Sink> class Touch {
    Tap<Sink> tap_;
    wl_surface *surface_;
    wl_touch *touch_=nullptr;
    static void down(void *data,wl_touch*,uint32_t,uint32_t,wl_surface *surface,
                     int32_t id,wl_fixed_t x,wl_fixed_t y) {
        auto &s=*static_cast<Touch*>(data);
        if(surface!=s.surface_) {s.tap_.cancel();return;}
        s.tap_.down(id,QPoint(wl_fixed_to_int(x),wl_fixed_to_int(y)));
    }
    static void up(void *data,wl_touch*,uint32_t,uint32_t,int32_t id) {
        static_cast<Touch*>(data)->tap_.up(id);
    }
    static void motion(void *data,wl_touch*,uint32_t,int32_t id,wl_fixed_t x,wl_fixed_t y) {
        static_cast<Touch*>(data)->tap_.motion(id,QPoint(wl_fixed_to_int(x),wl_fixed_to_int(y)));
    }
    static void frame(void*,wl_touch*) {}
    static void cancelled(void *data,wl_touch*) {static_cast<Touch*>(data)->tap_.cancel();}
    static void shape(void*,wl_touch*,int32_t,wl_fixed_t,wl_fixed_t) {}
    static void orientation(void*,wl_touch*,int32_t,wl_fixed_t) {}
    inline static const wl_touch_listener listener_{down,up,motion,frame,cancelled,shape,orientation};
public:
    Touch(wl_seat *seat,wl_surface *surface,const Raster &raster,Sink &sink)
        :tap_(raster,sink),surface_(surface) {
        // Caller must have received WL_SEAT_CAPABILITY_TOUCH before binding.
        if(!seat || !surface) return;
        touch_=wl_seat_get_touch(seat);
        if(touch_ && wl_touch_add_listener(touch_,&listener_,this)!=0) {
            wl_touch_destroy(touch_);touch_=nullptr;
        }
    }
    Touch(const Touch&)=delete;
    Touch& operator=(const Touch&)=delete;
    ~Touch() {
        tap_.cancel();
        if(touch_) {
            if(wl_touch_get_version(touch_)>=WL_TOUCH_RELEASE_SINCE_VERSION) wl_touch_release(touch_);
            else wl_touch_destroy(touch_);
        }
    }
    bool ready() const {return touch_!=nullptr;}
    void cancel() {tap_.cancel();}
};
}
