// FutoXBoard non-commercial Linux research port. See LICENSE.md.
// The caller must provide the compositor-authorized input-method proxy.
// All calls and Wayland dispatch run on the same event-loop thread.
#pragma once
#include "session.h"
#include "input-method-client.h"
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace fxb {
// Conservative text-input-v1 policy: only normal/alpha fields, with
// known non-sensitive hint bits. No prediction by default or on unknown bits.
inline bool predictionAllowed(uint32_t hint,uint32_t purpose) {
    return (hint & ~0x3fu)==0 && purpose<=1;
}
inline bool validCommit(std::string_view s) {
    if (s.empty() || s.size()>4096) return false;
    size_t i=0;
    while(i<s.size()) {
        unsigned c=static_cast<unsigned char>(s[i++]), n=0, min=0;
        if(c<0x80) {}
        else if(c>=0xc2 && c<=0xdf) { c&=31;n=1;min=0x80; }
        else if(c>=0xe0 && c<=0xef) { c&=15;n=2;min=0x800; }
        else if(c>=0xf0 && c<=0xf4) { c&=7;n=3;min=0x10000; }
        else return false;
        if(n>s.size()-i) return false;
        while(n--) {
            unsigned x=static_cast<unsigned char>(s[i++]);
            if((x&0xc0)!=0x80) return false;
            c=(c<<6)|(x&63);
        }
        if(!c || c<min || c>0x10ffff || (c>=0xd800 && c<=0xdfff)) return false;
    }
    return true;
}
class Client {
    zwp_input_method_v1 *method_=nullptr;
    zwp_input_method_context_v1 *active_=nullptr;
    std::vector<zwp_input_method_context_v1*> contexts_;
    InputSession gate_;
    bool failed_=false;
    bool live(zwp_input_method_context_v1 *c) const {return !failed_ && c==active_ && c;}
    static void surrounding(void *p,zwp_input_method_context_v1 *c,const char*,uint32_t,uint32_t) {
        // Do not read, store, log or forward surrounding text.
        auto &self=*static_cast<Client*>(p);
        if(self.live(c)) self.gate_.invalidate();
    }
    static void reset(void *p,zwp_input_method_context_v1 *c) {
        auto &s=*static_cast<Client*>(p);if(s.live(c)) s.gate_.reset();
    }
    static void type(void *p,zwp_input_method_context_v1 *c,uint32_t hint,uint32_t purpose) {
        auto &s=*static_cast<Client*>(p);if(s.live(c)) s.gate_.contentType(!predictionAllowed(hint,purpose));
    }
    static void action(void*,zwp_input_method_context_v1*,uint32_t,uint32_t) {}
    static void state(void *p,zwp_input_method_context_v1 *c,uint32_t serial) {
        auto &s=*static_cast<Client*>(p);if(s.live(c)) s.gate_.commitState(serial);
    }
    static void language(void *p,zwp_input_method_context_v1 *c,const char*) {
        auto &s=*static_cast<Client*>(p);if(s.live(c)) s.gate_.invalidate();
    }
    inline static const zwp_input_method_context_v1_listener contextListener_{
        surrounding,reset,type,action,state,language
    };
    static void activate(void *p,zwp_input_method_v1*,zwp_input_method_context_v1 *c) {
        auto &s=*static_cast<Client*>(p);
        if(!c) {s.failed_=true;s.gate_.deactivate();return;}
        try { s.contexts_.push_back(c); }
        catch (...) {s.failed_=true;s.gate_.deactivate();zwp_input_method_context_v1_destroy(c);return;}
        if(zwp_input_method_context_v1_add_listener(c,&contextListener_,p)!=0) {
            s.failed_=true;s.gate_.deactivate();return;
        }
        s.active_=c;
        if(!s.failed_) s.gate_.activate();
    }
    static void deactivate(void *p,zwp_input_method_v1*,zwp_input_method_context_v1 *c) {
        auto &s=*static_cast<Client*>(p);
        auto it=std::find(s.contexts_.begin(),s.contexts_.end(),c);
        if(it==s.contexts_.end()) return;
        if(c==s.active_) {s.active_=nullptr;s.gate_.deactivate();}
        zwp_input_method_context_v1_destroy(c);
        s.contexts_.erase(it);
    }
    inline static const zwp_input_method_v1_listener methodListener_{activate,deactivate};
public:
    // Owns proxy on construction. Destroy before the display is disconnected.
    explicit Client(zwp_input_method_v1 *proxy):method_(proxy) {
        failed_=!method_ || zwp_input_method_v1_add_listener(method_,&methodListener_,this)!=0;
    }
    Client(const Client&)=delete;
    Client& operator=(const Client&)=delete;
    ~Client() {
        gate_.deactivate();
        for(auto *c:contexts_) zwp_input_method_context_v1_destroy(c);
        if(method_) zwp_input_method_v1_destroy(method_);
    }
    bool ready() const {return !failed_;}
    std::optional<InputTicket> ticket() const {return failed_?std::nullopt:gate_.ticket();}
    bool canPredict(const InputTicket& t) const {return live(active_) && gate_.canPredict(t);}
    // Explicit UI action only. No automatic key injection or hardware grabs.
    bool commit(const InputTicket &t,std::string_view text,bool candidate=false) {
        if(!live(active_) || !gate_.canCommit(t) || (candidate && !gate_.canPredict(t)) || !validCommit(text)) return false;
        // Wayland string requires NUL termination; allocation precedes the request.
        const std::string value(text);
        zwp_input_method_context_v1_commit_string(active_,t.serial,value.c_str());
        gate_.commitState(t.serial); // invalidate all older delayed candidates
        return true;
    }
};
} // namespace fxb
