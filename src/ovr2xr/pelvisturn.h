#pragma once

namespace dlvr {

// Only a matching first-person visual on the thread running its native
// update can opt out of the delayed pelvis turn. A nested update owns its
// own counters and restores the enclosing scope, even when disabled.
class PelvisTurnScope {
public:
    using Guard = bool (*)(void*);

    PelvisTurnScope(void* vis, bool enabled, Guard guard) noexcept
        : previous_(current_), vis_(vis), guard_(enabled ? guard : nullptr)
    {
        current_ = this;
    }
    ~PelvisTurnScope() noexcept { current_ = previous_; }
    PelvisTurnScope(const PelvisTurnScope&) = delete;
    PelvisTurnScope& operator=(const PelvisTurnScope&) = delete;

    unsigned calls = 0, allowed = 0, overridden = 0;

    // A false game answer already tracks facing directly. For true
    // answers the caller checks live ownership and action state.
    static bool Filter(void* vis, bool game)
    {
        auto* s = current_;
        if (!s || !vis || vis != s->vis_) { return game; }
        ++s->calls;
        if (!game) { return false; }
        ++s->allowed;
        if (!s->guard_ || !s->guard_(vis)) { return true; }
        ++s->overridden;
        return false;
    }

private:
    inline static thread_local PelvisTurnScope* current_ = nullptr;
    PelvisTurnScope* previous_;
    void* vis_;
    Guard guard_;
};

// Called from the camera worker until the supported module is loaded.
void PelvisTurnInstall();

}  // namespace dlvr
