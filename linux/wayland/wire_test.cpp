// FutoXBoard non-commercial research port. See LICENSE.md.
// Synthetic compositor fixture only; never connects to a desktop.
#include "key_dispatch.h"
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
    zwp_input_method_context_v1_send_content_type(r,0x80,8);
    zwp_input_method_context_v1_send_commit_state(r,8);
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
    {
        fxb::Connection connection;
        CHECK(connection.connectFd(fd[1]));
        CHECK(!connection.createPanel()); // fixture deliberately offers no panel
        const auto ticket=connection.ticket();
        CHECK(ticket && ticket->serial==7 && connection.canPredict(*ticket));
        fxb::KeyDispatch keys(connection);
        CHECK(!keys.release("unpressed"));
        CHECK(keys.press()); keys.cancel();
        CHECK(!keys.release("cancelled"));
        CHECK(keys.press() && !keys.release(""));
        CHECK(keys.press() && keys.release("привіт"));
        CHECK(!keys.release("duplicate"));
        CHECK(!connection.commit(*ticket,"stale"));
        CHECK(keys.press()); // captured before password context update
        CHECK(connection.roundtrip());
        CHECK(f.commits.load()==1 && f.correct.load());
        const auto secret=connection.ticket();
        CHECK(secret && secret->serial==8 && !connection.canPredict(*secret));
        CHECK(!keys.release("stale after state change"));
        CHECK(keys.press() && !keys.release("candidate",true));
        CHECK(connection.roundtrip());
        CHECK(f.commits.load()==1);
    }
    f.stopped=true;server.join();
    wl_display_destroy_clients(f.display);
    wl_display_destroy(f.display);
    std::puts("Wayland wire commit PASS (isolated server)");
    return 0;
}
