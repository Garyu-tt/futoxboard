// FutoXBoard non-commercial Linux research port. See LICENSE.md.
// This owns a fresh wl_surface; it never changes the role of a Qt window.
// Caller owns the authorized globals, output and submitted buffers.
#pragma once
#include "input-method-client.h"
#include <cstdint>

namespace fxb {
class Panel {
    wl_surface *surface_=nullptr;
    zwp_input_panel_surface_v1 *role_=nullptr;
public:
    Panel(wl_compositor *compositor,zwp_input_panel_v1 *panel,wl_output *output) {
        if(!compositor || !panel || !output) return;
        surface_=wl_compositor_create_surface(compositor);
        if(!surface_) return;
        role_=zwp_input_panel_v1_get_input_panel_surface(panel,surface_);
        if(!role_) {wl_surface_destroy(surface_);surface_=nullptr;return;}
        zwp_input_panel_surface_v1_set_toplevel(role_,output,
            ZWP_INPUT_PANEL_SURFACE_V1_POSITION_CENTER_BOTTOM);
    }
    Panel(const Panel&)=delete;
    Panel& operator=(const Panel&)=delete;
    ~Panel() {
        if(role_) zwp_input_panel_surface_v1_destroy(role_);
        if(surface_) wl_surface_destroy(surface_);
    }
    wl_surface *surface() const {return ready()?surface_:nullptr;}
    bool ready() const {return surface_ && role_;}
    // A buffer must remain valid until the compositor releases it.
    // Dimensions are surface-local, not buffer pixel dimensions.
    bool present(wl_buffer *buffer,int32_t width,int32_t height) {
        if(!ready() || !buffer || width<=0 || height<=0 ||
           width>8192 || height>8192) return false;
        wl_surface_attach(surface_,buffer,0,0);
        wl_surface_damage(surface_,0,0,width,height);
        wl_surface_commit(surface_);
        return true;
    }
    bool hide() {
        if(!ready()) return false;
        wl_surface_attach(surface_,nullptr,0,0);
        wl_surface_commit(surface_);
        return true;
    }
};
}
