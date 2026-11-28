// FutoXBoard non-commercial Linux research port. See LICENSE.md.
#include "session.h"
#include <cstdio>
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); return 1; } } while(0)
int main() {
    fxb::InputSession s;
    CHECK(!s.ticket());
    CHECK(s.activate());
    CHECK(!s.ticket());
    s.commitState(0); // Zero is a valid serial.
    const auto unknown = s.ticket();
    CHECK(unknown && s.canCommit(*unknown) && !s.canPredict(*unknown));
    s.contentType(false);
    CHECK(!s.ticket() && !s.canCommit(*unknown));
    s.commitState(1);
    const auto ordinary = s.ticket();
    CHECK(ordinary && s.canPredict(*ordinary));
    s.commitState(1); // Identical wire serial must invalidate delayed work.
    CHECK(!s.canCommit(*ordinary));
    const auto fresh = s.ticket();
    CHECK(fresh && s.canPredict(*fresh));
    s.contentType(true);
    CHECK(!s.canPredict(*fresh));
    s.commitState(2);
    const auto secret = s.ticket();
    CHECK(secret && s.canCommit(*secret) && !s.canPredict(*secret));
    s.reset();
    CHECK(!s.ticket() && !s.canCommit(*secret));
    s.commitState(3);
    CHECK(s.ticket() && !s.canPredict(*s.ticket()));
    s.deactivate();
    CHECK(!s.ticket());
    s.commitState(4);
    CHECK(!s.ticket());
    CHECK(s.activate());
    s.contentType(false);
    s.commitState(1);
    CHECK(s.ticket() && s.canPredict(*s.ticket()) && !s.canCommit(*fresh));
    s.commitState(0xffffffffu);
    auto last = s.ticket();
    s.commitState(0);
    CHECK(last && !s.canCommit(*last) && s.ticket()->serial==0);
    std::puts("Input-method session gate PASS");
}
