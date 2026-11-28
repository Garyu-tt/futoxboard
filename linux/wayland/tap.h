// FutoXBoard non-commercial research port. See LICENSE.md.
#pragma once
#include "raster.h"
#include <cstdint>
#include <string_view>
#include <set>

namespace fxb {
// Sink must implement press(), cancel(), release(text), and shift().
// One finger only. Crossing a key boundary or adding a second finger
// cancels the tap; no gesture prediction is implemented here.
template<class Sink> class Tap {
    const Raster &raster_;
    Sink &sink_;
    std::set<int32_t> contacts_;
    std::optional<int32_t> id_;
    std::optional<RasterKey> key_;
public:
    Tap(const Raster &raster,Sink &sink):raster_(raster),sink_(sink){}
    void cancelTap() {id_.reset();key_.reset();sink_.cancel();}
    void cancel() {contacts_.clear();cancelTap();}
    bool down(int32_t id,QPoint p) {
        if(!contacts_.insert(id).second || contacts_.size()!=1) {cancelTap();return false;}
        auto key=raster_.hit(p);
        if(!key || !sink_.press()) return false;
        id_=id;key_=std::move(key);return true;
    }
    void motion(int32_t id,QPoint p) {
        if(id_ && *id_==id && !key_->rect.contains(p)) cancelTap();
    }
    bool up(int32_t id) {
        if(!contacts_.erase(id) || !id_ || *id_!=id) return false;
        const auto key=*key_;
        id_.reset();key_.reset();
        if(key.action=="$shift") return sink_.shift();
        if(key.action=="$space") return sink_.release(" ");
        if(!key.action.isEmpty()) {sink_.cancel();return false;}
        const auto utf8=key.text.toUtf8();
        return sink_.release(std::string_view(utf8.constData(),size_t(utf8.size())));
    }
};
}
