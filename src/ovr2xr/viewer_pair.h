#pragma once

namespace dlvr::viewer_motion {

// A texture pointer identifies a slot, not a frame. Only pair a fresh pair
// of scene passes with the very next submission of the same eye atlas.
struct Pair {
    const void* target = nullptr;
    unsigned eyes = 0;
    unsigned copied = 0;
    unsigned width = 0, height = 0;
    bool rejected = false;
    void Composite(const void* texture)
    {
        if (!texture || (target && target != texture)) { rejected = true; }
        target = texture;
    }
    bool Scene(int eye)
    {
        if (eye < 0 || eye > 1 || (eyes & (1u << eye))) { rejected = true; return false; }
        eyes |= 1u << eye;
        return !rejected;
    }
    // Pair the *newly copied* textures, independent of which cached SRVs
    // still exist from earlier submissions. A partial resolution change
    // drops one frame rather than mixing differently shaped depth maps.
    bool Copied(int eye, unsigned w, unsigned h)
    {
        if (rejected || eye < 0 || eye > 1 || !(eyes & (1u << eye)) ||
            (copied & (1u << eye)) || !w || !h ||
            (copied && (w != width || h != height))) {
            rejected = true;
            return false;
        }
        copied |= 1u << eye;
        width = w;
        height = h;
        return true;
    }
    bool Complete(int primary, bool stereo) const
    {
        if (!Ready() || primary < 0 || primary > 1) { return false; }
        return copied == (stereo ? 3u : 1u << primary);
    }
    bool Ready() const { return !rejected && eyes == 3 && target; }
};

struct History {
    double time = 0.0;
    unsigned w = 0, h = 0;
    int eye = -1;
    float Advance(double now, unsigned width, unsigned height, int selected, bool valid)
    {
        if (!valid || !(now > 0) || !width || !height || selected < 0 || selected > 1) {
            *this = {};
            return 0;
        }
        const double dt = now - time;
        const bool continuous = w == width && h == height && eye == selected && dt >= .003 && dt <= .075;
        *this = {now,width,height,selected};
        return continuous ? static_cast<float>(dt) : 0.f;
    }
};

// Half-exposure in units of the game render interval. Use every game frame
// for timing, even when the mirror is capped lower than headset refresh.
inline float Exposure(int percent, float dt)
{
    if (percent <= 0 || !(dt >= .003f && dt <= .075f)) { return 0.f; }
    const float scale = .018f * (percent > 100 ? 100 : percent) * .01f / dt;
    return scale > 2.f ? 2.f : scale;
}

} // namespace dlvr::viewer_motion
