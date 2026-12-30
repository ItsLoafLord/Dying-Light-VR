#pragma once
#include "desktop21_gpu.inl"
#include "viewer_capture.h"
#include "viewer_motion.h"
#include "viewer_pair.h"

namespace dlvr::deskmirror {

// GBuffer bindings arrive before the per-eye camera. Keep one pending
// source, then copy to the matching private eye texture at tonemap, before
// the game overwrites its attachments with the other eye. The ready atlas
// pointer is an identity token only and never owns a swapchain image.
struct MotionStream {
    viewer_motion::Capture pending, capture[2];
    viewer_motion::Pair pair;
    viewer_motion::History history;
    viewer_motion::Projection next[2], projection[2];
    ID3D11DeviceContext* ctx = nullptr;
    ID3D11Device* sourceDevice = nullptr; // borrowed for context identity
    DWORD owner = 0;
    int eye = -1;
    bool dual = false, velocity = false;
    const void* readyTarget = nullptr;
    float transform[2][16]{};
    float seconds = 0;
    long binds = 0, scenes = 0, identified = 0, copied = 0, pairs = 0, draws = 0, stereoDraws = 0;
    bool announced = false;

    bool Active() const { return ctx && owner == GetCurrentThreadId(); }

    void Stop()
    {
        pending.Shutdown();
        for (auto& c : capture) { c.Shutdown(); }
        if (ctx) { ctx->Release(); ctx = nullptr; }
        sourceDevice = nullptr;
        owner = 0;
        eye = -1;
        dual = velocity = false;
        pair = {};
        history = {};
        readyTarget = nullptr;
        seconds = 0;
        for (auto& p : next) { p = {}; }
        for (auto& p : projection) { p = {}; }
    }

    void Bind()
    {
        if (Active() && pending.Bind(ctx)) {
            readyTarget = nullptr;
            ++binds;
        }
    }

    void Scene(const float* vp, const float optics[2][4])
    {
        if (!Active()) { return; }
        readyTarget = nullptr;
        ++scenes;
        viewer_motion::Projection p;
        if (!viewer_motion::Identify(p, vp, pending.inputWidth, pending.inputHeight, optics)) {
            pair.rejected = true;
        } else if (pair.Scene(p.eye)) {
            ++identified;
            if (dual || p.eye == eye) {
                auto& slot = capture[p.eye];
                if (pending.CopyTo(ctx, slot, velocity) && pair.Copied(p.eye, slot.width, slot.height)) {
                    next[p.eye] = p;
                    ++copied;
                } else {
                    pair.rejected = true;
                }
            }
        }
        pending.ClearInputs();
    }

    void Submit(ID3D11Device* device, int wanted, bool allowed, double now, bool both, bool needVelocity)
    {
        readyTarget = nullptr;
        if (!allowed || !device || wanted < 0 || wanted > 1) {
            if (ctx) { Stop(); }
            return;
        }
        both = both && wanted == 1;
        if (eye != wanted || dual != both || device != sourceDevice || !Active()) {
            Stop();
            device->GetImmediateContext(&ctx);
            sourceDevice = device;
            owner = GetCurrentThreadId();
            eye = wanted;
            dual = both;
            velocity = needVelocity;
            return;
        }
        velocity = needVelocity;
        pending.ClearInputs();
        // Require this submit's copies. A previously allocated texture is
        // never evidence that the eye was captured this frame.
        const bool ok = pair.Complete(wanted, dual);
        seconds = history.Advance(now, pair.width, pair.height, wanted, ok);
        if (ok) {
            // Stereo needs current depth even on a cut or the first valid
            // frame. Only temporal effects depend on a previous projection.
            if (seconds > 0 &&
                (!viewer_motion::Reproject(transform[eye], next[eye], projection[eye]) ||
                 (dual && !viewer_motion::Reproject(transform[0], next[0], projection[0])))) {
                seconds = 0;
            }
            readyTarget = pair.target;
            ++pairs;
        }
        for (int i=0; i<2; ++i) {
            projection[i] = ok ? next[i] : viewer_motion::Projection{};
            next[i] = {};
        }
        pair = {};
    }

    bool StereoReady(ID3D11Texture2D* shown) const
    {
        return dual && eye == 1 && shown && readyTarget == shown && Active() &&
               projection[0].eye == 0 && projection[1].eye == 1 &&
               capture[0].depth && capture[1].depth;
    }

    template<class Effect>
    void Attach(desktop21::Constants& cb, Effect& effect, ID3D11Texture2D* shown, int gameEye,
                const desktop21::Settings& settings, bool continuous)
    {
        for (auto& input : effect.inputs) { input = nullptr; }
        for (auto& m : cb.motion) { m = 0.f; }
        const bool stereo = cb.stereo.enabled > 0.f;
        if (!shown || readyTarget != shown || gameEye != eye || !Active() || (stereo && !StereoReady(shown))) {
            cb.stereo.enabled = 0.f;
            return;
        }
        const bool canBlur = continuous && seconds > 0.f;
        if (canBlur) {
            cb.motion[0] = viewer_motion::Exposure(settings.runPct, seconds);
            if (capture[eye].motion && (!stereo || capture[0].motion)) {
                cb.motion[1] = viewer_motion::Exposure(settings.objectPct, seconds);
            }
        }
        const bool blur = cb.motion[0] > 0.f || cb.motion[1] > 0.f;
        if (!stereo && !blur) { return; }
        cb.motion[2] = projection[eye].nearM;
        cb.motion[3] = blur ? 1.f : 0.f;
        const auto bindEye = [&](int index, int slot, float* geometry, float* matrix) {
            const auto& c = capture[index];
            geometry[0] = static_cast<float>(c.width);
            geometry[1] = static_cast<float>(c.height);
            geometry[2] = projection[index].jitterUv[0];
            geometry[3] = projection[index].jitterUv[1];
            if (blur) {
                for (int i=0; i<16; ++i) { matrix[i] = transform[index][i]; }
            }
            if (cb.motion[1] > 0.f) { effect.inputs[slot] = c.motion; }
            effect.inputs[slot+1] = c.depth;
        };
        bindEye(eye, 0, cb.geometry, cb.reproject);
        if (stereo) {
            bindEye(0, 2, cb.leftGeometry, cb.leftReproject);
            ++stereoDraws;
        }
        if (blur) { ++draws; }
    }
};

} // namespace dlvr::deskmirror
