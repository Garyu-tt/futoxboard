// FutoXBoard non-commercial research port; see LICENSE.md.
// Isolated compositor fixture; no connection to the user's desktop.
#include "connection.h"
#include "shm_frame.h"
#include "input-method-server.h"
#include <wayland-server-core.h>
#include <wayland-server-protocol.h>
#include <QImage>
#include <atomic>
#include <thread>
#include <sys/socket.h>
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do {if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::abort();}}while(0)
struct Fixture {
    wl_display *display=nullptr;
    wl_resource *pending=nullptr,*held=nullptr;
    std::atomic<int> frames{0};
    std::atomic<bool> stop{false};
};
static void destroy(wl_client*,wl_resource *r){wl_resource_destroy(r);}
static void attach(wl_client*,wl_resource *r,wl_resource *buffer,int32_t,int32_t){
    static_cast<Fixture*>(wl_resource_get_user_data(r))->pending=buffer;
}
static void damage(wl_client*,wl_resource*,int32_t,int32_t,int32_t,int32_t){}
static void commit(wl_client*,wl_resource *r){
    auto &f=*static_cast<Fixture*>(wl_resource_get_user_data(r));
    if(!f.pending)return;
    auto *b=wl_shm_buffer_get(f.pending);
    CHECK(b && wl_shm_buffer_get_width(b)==320 && wl_shm_buffer_get_height(b)==120);
    CHECK(wl_shm_buffer_get_stride(b)==1280 && wl_shm_buffer_get_format(b)==WL_SHM_FORMAT_ARGB8888);
    wl_shm_buffer_begin_access(b);
    uint32_t pixel=0;
    std::memcpy(&pixel,wl_shm_buffer_get_data(b),4);
    wl_shm_buffer_end_access(b);
    const int count=++f.frames;
    CHECK(pixel==(count==1?0xff112233u:count==2?0xff445566u:0xff778899u));
    if(count==1) f.held=f.pending;
    else {
        if(f.held){CHECK(f.held!=f.pending);wl_buffer_send_release(f.held);f.held=nullptr;}
        wl_buffer_send_release(f.pending);
    }
    f.pending=nullptr;
}
static const auto surfaceImpl=[]{
    struct wl_surface_interface i{};
    i.destroy=destroy;i.attach=attach;i.damage=damage;i.commit=commit;return i;
}();
static void createSurface(wl_client *c,wl_resource *r,uint32_t id){
    auto *s=wl_resource_create(c,&wl_surface_interface,1,id);CHECK(s);
    wl_resource_set_implementation(s,&surfaceImpl,wl_resource_get_user_data(r),nullptr);
}
static const auto compositorImpl=[]{
    struct wl_compositor_interface i{};i.create_surface=createSurface;return i;
}();
static void bindCompositor(wl_client *c,void *data,uint32_t v,uint32_t id){
    auto *r=wl_resource_create(c,&wl_compositor_interface,v,id);CHECK(r);
    wl_resource_set_implementation(r,&compositorImpl,data,nullptr);
}
static void topLevel(wl_client*,wl_resource*,wl_resource *output,uint32_t position){
    CHECK(output && position==ZWP_INPUT_PANEL_SURFACE_V1_POSITION_CENTER_BOTTOM);
}
static const auto roleImpl=[]{
    struct zwp_input_panel_surface_v1_interface i{};i.set_toplevel=topLevel;return i;
}();
static void createRole(wl_client *c,wl_resource*,uint32_t id,wl_resource *s){
    CHECK(s);
    auto *r=wl_resource_create(c,&zwp_input_panel_surface_v1_interface,1,id);CHECK(r);
    wl_resource_set_implementation(r,&roleImpl,nullptr,nullptr);
}
static const auto panelImpl=[]{
    struct zwp_input_panel_v1_interface i{};i.get_input_panel_surface=createRole;return i;
}();
static void bindPanel(wl_client *c,void*,uint32_t v,uint32_t id){
    auto *r=wl_resource_create(c,&zwp_input_panel_v1_interface,v,id);CHECK(r);
    wl_resource_set_implementation(r,&panelImpl,nullptr,nullptr);
}
static void bindOutput(wl_client *c,void*,uint32_t v,uint32_t id){
    auto *r=wl_resource_create(c,&wl_output_interface,v,id);CHECK(r);
    wl_resource_set_implementation(r,nullptr,nullptr,nullptr);
}
static void bindMethod(wl_client *c,void*,uint32_t v,uint32_t id){
    auto *r=wl_resource_create(c,&zwp_input_method_v1_interface,v,id);CHECK(r);
    wl_resource_set_implementation(r,nullptr,nullptr,nullptr);
}
int main(){
    Fixture f;f.display=wl_display_create();CHECK(f.display);
    CHECK(wl_display_init_shm(f.display)==0);
    CHECK(wl_global_create(f.display,&wl_compositor_interface,1,&f,bindCompositor));
    CHECK(wl_global_create(f.display,&wl_output_interface,1,&f,bindOutput));
    CHECK(wl_global_create(f.display,&zwp_input_panel_v1_interface,1,&f,bindPanel));
    CHECK(wl_global_create(f.display,&zwp_input_method_v1_interface,1,&f,bindMethod));
    int fd[2];CHECK(socketpair(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0,fd)==0);
    CHECK(wl_client_create(f.display,fd[0]));
    std::thread server([&]{while(!f.stop){CHECK(wl_event_loop_dispatch(wl_display_get_event_loop(f.display),10)>=0);wl_display_flush_clients(f.display);}});
    {
        fxb::Connection c;CHECK(c.connectFd(fd[1]) && c.sharedMemory() && c.createPanel());
        fxb::ShmFrames frames;CHECK(frames.init(c.sharedMemory(),320,120));
        QImage frame(320,120,QImage::Format_ARGB32_Premultiplied);
        frame.fill(0xff112233u);CHECK(frames.present(*c.panel(),frame));
        frame.fill(0xff445566u);CHECK(frames.present(*c.panel(),frame));
        frame.fill(0xff778899u);CHECK(!frames.present(*c.panel(),frame));
        CHECK(c.roundtrip() && f.frames==2);
        CHECK(frames.present(*c.panel(),frame));
        CHECK(c.roundtrip() && f.frames==3);
        CHECK(c.panel()->hide() && c.roundtrip());
    }
    f.stop=true;server.join();wl_display_destroy_clients(f.display);wl_display_destroy(f.display);
    std::puts("Wayland shared memory double-buffer PASS");
}
