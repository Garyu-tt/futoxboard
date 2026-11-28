// FutoXBoard non-commercial research port. See LICENSE.md.
// UI adapter: capture session at press time; never commit across focus changes.
#pragma once
#include "connection.h"
#include <optional>
#include <string_view>

namespace fxb {
class KeyDispatch {
    Connection &connection_;
    std::optional<InputTicket> pressed_;
public:
    explicit KeyDispatch(Connection &connection):connection_(connection) {}
    bool press() {
        pressed_=connection_.ticket();
        return pressed_.has_value();
    }
    void cancel() {pressed_.reset();}
    bool release(std::string_view text,bool candidate=false) {
        if(!pressed_) return false;
        const auto t=*pressed_;
        pressed_.reset();
        return connection_.commit(t,text,candidate);
    }
};
}
