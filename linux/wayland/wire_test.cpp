// FutoXBoard non-commercial research port. See LICENSE.md.
// Synthetic compositor fixture only; never connects to a desktop.
#include "client.h"
#include "input-method-server.h"
#include <wayland-server-core.h>
#include <sys/socket.h>
#include <unistd.h>
#include <thread>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <atomic>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x); std::abort(); } } while(0)
struct Fixture {
    wl_display *display=nullptr;
    wl_resource *method=nullptr, *context=nullptr;
    std::atomic<unsigned> commits{0};
    std::atomic<bool> correct{false};
    std::atomic<bool> stopped{false};
};
static void destroy_context(wl_client*,wl_resource *r) { wl_resource_destroy(r); }
static void commit(wl_client*,wl_resource *r,uint32_t serial,const char *text) {
    auto *f=static_cast<Fixture*>(wl_resource_get_user_data(r));
    f->correct=(serial==7 && std::strcmp(text,"привіт")==0);
    ++f->commits;
}
static const auto context_impl=[] {
    struct zwp_input_method_context_v1_interface impl{};
    impl.destroy=destroy_context;
    impl.commit_string=commit;
    return impl;
}();
static void bind_method(wl_client *c,void *data,uint32_t version,uint32_t id) {
    auto *f=static_cast<Fixture*>(data);
    f->method=wl_resource_create(c,&zwp_input_method_v1_interface,version,id);
    CHECK(f->method);
    wl_resource_set_implementation(f->method,nullptr,f,nullptr);
    f->context=wl_resource_create(c,&zwp_input_method_context_v1_interface,1,0);
    CHECK(f->context);
    wl_resource_set_implementation(f->context,&context_impl,f,nullptr);
    zwp_input_method_v1_send_activate(f->method,f->context);
    zwp_input_method_context_v1_send_content_type(f->context,0,0);
    zwp_input_method_context_v1_send_commit_state(f->context,7);
}
struct Registry { zwp_input_method_v1 *method=nullptr; };
static void global(void *data,wl_registry *r,uint32_t name,const char *iface,uint32_t version) {
    auto *reg=static_cast<Registry*>(data);
    if(std::strcmp(iface,"zwp_input_method_v1")==0 && version>=1)
        reg->method=static_cast<zwp_input_method_v1*>(wl_registry_bind(r,name,&zwp_input_method_v1_interface,1));
}
static void removed(void*,wl_registry*,uint32_t) {}
int main() {
    Fixture f;
    f.display=wl_display_create(); CHECK(f.display);
    CHECK(wl_global_create(f.display,&zwp_input_method_v1_interface,1,&f,bind_method));
    int fd[2];CHECK(socketpair(AF_UNIX,SOCK_STREAM|SOCK_CLOEXEC,0,fd)==0);
    CHECK(wl_client_create(f.display,fd[0]));
    std::thread server([&] {
        while(!f.stopped.load()) {
            CHECK(wl_event_loop_dispatch(wl_display_get_event_loop(f.display),10)>=0);
            wl_display_flush_clients(f.display);
        }
    });
    auto *display=wl_display_connect_to_fd(fd[1]);CHECK(display);
    auto *registry=wl_display_get_registry(display);CHECK(registry);
    Registry reg;
    static const wl_registry_listener listener{global,removed};
    CHECK(wl_registry_add_listener(registry,&listener,&reg)==0);
    CHECK(wl_display_roundtrip(display)>=0);
    CHECK(reg.method);
    {
        fxb::Client client(reg.method);
        CHECK(client.ready());
        CHECK(wl_display_roundtrip(display)>=0);
        const auto ticket=client.ticket();
        CHECK(ticket && ticket->serial==7 && client.canPredict(*ticket));
        CHECK(!client.commit(*ticket,""));
        CHECK(client.commit(*ticket,"привіт"));
        CHECK(!client.commit(*ticket,"stale"));
        CHECK(wl_display_roundtrip(display)>=0);
        CHECK(f.commits.load()==1 && f.correct.load());
    }
    CHECK(wl_display_roundtrip(display)>=0);
    wl_registry_destroy(registry);
    wl_display_disconnect(display);
    f.stopped=true;server.join();
    wl_display_destroy_clients(f.display);
    wl_display_destroy(f.display);
    std::puts("Wayland wire commit PASS (isolated server)");
    return 0;
}
