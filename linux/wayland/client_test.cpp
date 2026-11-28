// FutoXBoard non-commercial Linux research port. See LICENSE.md.
#include "client.h"
#include "panel.h"
#include <cstdio>
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x); return 1; } } while(0)
int main() {
    CHECK(fxb::validCommit("привіт"));
    CHECK(fxb::validCommit("🙂"));
    CHECK(!fxb::validCommit(""));
    CHECK(!fxb::validCommit(std::string_view("a\0b",3)));
    CHECK(!fxb::validCommit("\xc0\xaf"));
    CHECK(!fxb::validCommit("\xed\xa0\x80"));
    CHECK(!fxb::validCommit("\xf4\x90\x80\x80"));
    CHECK(!fxb::validCommit("\xe2\x82"));
    CHECK(!fxb::validCommit(std::string(4097,'a')));
    CHECK(fxb::predictionAllowed(0,0));
    CHECK(!fxb::predictionAllowed(0x40,0));
    CHECK(!fxb::predictionAllowed(0x80,0));
    CHECK(!fxb::predictionAllowed(0,8));
    CHECK(!fxb::predictionAllowed(0,9));
    CHECK(!fxb::predictionAllowed(0x80000000,0));
    fxb::InputSession s;
    CHECK(s.activate()); s.contentType(false); s.commitState(3);
    auto t=s.ticket(); CHECK(t && s.canPredict(*t));
    s.invalidate(); CHECK(!s.canCommit(*t));
    s.commitState(4); CHECK(s.ticket() && s.canPredict(*s.ticket()));
    fxb::Client unavailable(nullptr);
    CHECK(!unavailable.ready() && !unavailable.ticket());
    CHECK(!unavailable.commit(*t,"hello"));
    fxb::Panel panel(nullptr,nullptr,nullptr);
    CHECK(!panel.ready() && !panel.present(nullptr,360,240) && !panel.hide());
    std::puts("Wayland client build and validation PASS (no compositor)");
    return 0;
}
