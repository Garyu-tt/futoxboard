// FutoXBoard non-commercial Linux research port. See LICENSE.md.
// Transport-independent session state. No hardware key grabs or text capture.
#pragma once
#include <cstdint>
#include <limits>
#include <optional>

namespace fxb {
struct InputTicket {
    std::uint64_t generation;
    std::uint64_t revision;
    std::uint32_t serial;
};
class InputSession {
    std::uint64_t generation_ = 0;
    std::uint64_t revision_ = 0;
    std::optional<std::uint32_t> serial_;
    bool active_ = false;
    bool knownType_ = false;
    bool sensitive_ = true;
    bool exhausted_ = false;

    bool advance(std::uint64_t &n) {
        if (exhausted_ || n == std::numeric_limits<std::uint64_t>::max()) {
            exhausted_ = true;
            active_ = false;
            serial_.reset();
            return false;
        }
        ++n;
        return true;
    }
public:
    bool activate() {
        deactivate();
        active_ = advance(generation_);
        return active_;
    }
    void deactivate() {
        active_ = false;
        serial_.reset();
        knownType_ = false;
        sensitive_ = true;
    }
    void invalidate() {
        serial_.reset();
        advance(revision_);
    }
    void reset() {
        serial_.reset();
        knownType_ = false;
        sensitive_ = true;
        advance(revision_);
    }
    // Caller validates context identity before forwarding events.
    void contentType(bool sensitive) {
        if (!active_) return;
        serial_.reset();
        knownType_ = true;
        sensitive_ = sensitive;
        advance(revision_);
    }
    void commitState(std::uint32_t serial) {
        if (active_ && advance(revision_)) serial_ = serial;
    }
    std::optional<InputTicket> ticket() const {
        if (!active_ || !serial_) return std::nullopt;
        return InputTicket{generation_,revision_,*serial_};
    }
    bool canCommit(const InputTicket &t) const {
        const auto now = ticket();
        return now && t.generation == now->generation &&
               t.revision == now->revision && t.serial == now->serial;
    }
    bool canPredict(const InputTicket &t) const {
        return canCommit(t) && knownType_ && !sensitive_;
    }
};
} // namespace fxb
