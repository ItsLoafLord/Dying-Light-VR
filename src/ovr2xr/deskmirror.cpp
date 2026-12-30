// DESKTOP MIRROR, ONE EYE - see deskmirror.h for why and what; trace docs/traces/20261114_1030_desktop_mirror_single_eye.md.
#include "deskmirror.h"

#include <windows.h>
#include <d3dcompiler.h>
#include "desktop21_gpu.inl"
#include "viewer_capture.h"
#include "viewer_motion.h"
#include "viewer_pair.h"

#include <cstdint>
#include <cstdio>

#include "../common/log.h"
#include "deskmirror_logic.h"
#include "overlay.h"
#include "uipanel.h"

#define LOG(...) ::dlvr::LogTo("dlvr_ovr2xr.log", __VA_ARGS__)

namespace dlvr {
namespace deskmirror {

namespace {

// Jay 2026-11-14: "60FPS cap for the window ONLY is fine, but if it affects the refresh rate in HEADSET, then we'll have it set to the
// same AS the headset". The cap only spaces OUR draws; the engine's window copy + Present(0, 0) run every submit either way.
constexpr int    kLivePerSec     = 60;
constexpr double kReportEverySec = 30.0;
constexpr double kWindowEverySec = 2.0;   // how often the window handle is looked up again
constexpr int    kSrvCache       = 8;

int64_t g_freq = 0;
RateGate g_gate;

// The desktop window: the largest visible, unowned top-level window of this process (the engine's swap chain window).
HWND    g_hwnd = nullptr;
int64_t g_hwndAt = 0;
bool    g_hwndEverFound = false;

struct SrvEntry { ID3D11Texture2D* tex; ID3D11ShaderResourceView* srv; DXGI_FORMAT fmt; };
SrvEntry g_srv[kSrvCache] = {};
int      g_nSrv = 0;
ID3D11Texture2D*        g_rtvTex = nullptr;
ID3D11RenderTargetView* g_rtv = nullptr;
float g_mirW = 0.0f, g_mirH = 0.0f;

// 30 s tallies (render thread only).
int64_t g_reportAt = 0;
long g_live = 0, g_backdrop = 0, g_noSource = 0, g_noWindow = 0, g_minimised = 0, g_noView = 0, g_noFrame = 0, g_notInit = 0;
long g_dueCalls = 0;
bool g_firstDraw = false;
// Each refusal named ONCE (then counted in the 30 s line).
bool g_saidNoSource = false, g_saidNoWindow = false, g_saidMinimised = false, g_saidNoFrame = false, g_saidNotInit = false;

// The menu panel (trace 20261114_1125): the last Draw's crop as fractions of the view-0 rect, and this submit's fresh mirror.
bool             g_haveCrop = false;
double           g_cropF[4] = { 0.0, 0.0, 1.0, 1.0 };   // x, y, w, h as fractions of the eye rect
ID3D11Texture2D* g_fresh = nullptr;
long g_panelDraws = 0, g_panelFail = 0;
bool g_firstPanel = false, g_saidPanelFail = false;

// 1.2.7 reports the GBuffer bind, the fresh tonemap camera and the
// composite on the replay thread. Keep a private copy of only the selected
// eye. No engine texture is held after its tonemap event or the submit.
struct MotionStream {
    viewer_motion::Capture capture;
    viewer_motion::Pair pair;
    viewer_motion::History history;
    viewer_motion::Projection selected, previous;
    ID3D11DeviceContext* ctx = nullptr;
    DWORD owner = 0;
    int eye = -1;
    const void* readyTarget = nullptr;
    float transform[16]{};
    float seconds = 0;
    long binds = 0, scenes = 0, identified = 0, copied = 0, pairs = 0, draws = 0;
    bool announced = false;

    bool Active() const { return ctx && owner == GetCurrentThreadId(); }

    void Stop()
    {
        capture.Shutdown();
        if (ctx) { ctx->Release(); ctx = nullptr; }
        owner = 0;
        eye = -1;
        pair = {};
        history = {};
        readyTarget = nullptr;
        seconds = 0;
    }

    void Bind()
    {
        if (Active() && capture.Bind(ctx)) { ++binds; }
    }

    void Scene(const float* vp)
    {
        if (!Active()) { return; }
        ++scenes;
        uipanel::EyeTan t[2]{};
        uipanel::GameEyeTan(0, &t[0]);
        uipanel::GameEyeTan(1, &t[1]);
        const float optics[2][4] = {{t[0].l,t[0].r,t[0].u,t[0].d}, {t[1].l,t[1].r,t[1].u,t[1].d}};
        viewer_motion::Projection p;
        if (!viewer_motion::Identify(p, vp, capture.inputWidth, capture.inputHeight, optics)) {
            pair.rejected = true;
        } else if (pair.Scene(p.eye)) {
            ++identified;
            if (p.eye == eye) {
                if (capture.Copy(ctx)) { selected = p; ++copied; }
                else { pair.rejected = true; }
            }
        }
        capture.ClearInputs();
    }

    void Submit(ID3D11Device* device, int wanted, bool allowed, double now)
    {
        readyTarget = nullptr;
        if (!allowed || !device) {
            if (ctx) { Stop(); }
            return;
        }
        if (eye != wanted || !Active()) {
            Stop();
            device->GetImmediateContext(&ctx);
            owner = GetCurrentThreadId();
            eye = wanted;
            return;
        }
        capture.ClearInputs();
        const bool ok = pair.Ready() && selected.eye == wanted && capture.motion && capture.depth;
        seconds = history.Advance(now, capture.width, capture.height, wanted, ok);
        if (seconds > 0 && viewer_motion::Reproject(transform, selected, previous)) {
            readyTarget = pair.target;
            ++pairs;
        }
        if (ok) { previous = selected; }
        pair = {};
        selected = {};
    }

    void Attach(desktop21::Constants& cb, MirrorEffect& effect, ID3D11Texture2D* shown, int gameEye,
                const desktop21::Settings& settings, bool continuous)
    {
        effect.inputs[0] = effect.inputs[1] = nullptr;
        if (!continuous || !readyTarget || readyTarget != shown || gameEye != eye || !Active()) { return; }
        cb.motion[0] = viewer_motion::Exposure(settings.runPct, seconds);
        cb.motion[1] = viewer_motion::Exposure(settings.objectPct, seconds);
        if (cb.motion[0] == 0 && cb.motion[1] == 0) { return; }
        cb.motion[2] = previous.nearM;
        cb.motion[3] = 1.f;
        cb.geometry[0] = static_cast<float>(capture.width);
        cb.geometry[1] = static_cast<float>(capture.height);
        cb.geometry[2] = previous.jitterUv[0];
        cb.geometry[3] = previous.jitterUv[1];
        for (int i=0; i<16; ++i) { cb.reproject[i] = transform[i]; }
        effect.inputs[0] = capture.motion;
        effect.inputs[1] = capture.depth;
        ++draws;
        if (!announced) {
            LOG("[VIEWER21] first matched scene eye=%d RT3+depth=%ux%u running=%d object=%d",
                eye, capture.width, capture.height, settings.runPct, settings.objectPct);
            announced = true;
        }
    }
};
MotionStream g_motion;

// These resources are used only by the existing desktop mirror, on the
// submit thread. A failed setup falls back to the stock crop for the session.
struct Monitor {
    desktop21::Viewer viewer{};
    MirrorEffect effect{};
    bool failed = false, active = false;
    int lastEye = -1;
    RectI lastRect{};
    float lastAspect = 0;
    float effectiveHFov = 0;
    DXGI_FORMAT lastFormat = DXGI_FORMAT_UNKNOWN;
    double lastSample = 0;
    long draws = 0;

    void Reset()
    {
        viewer.Reset();
        lastSample = 0;
        active = false;
    }

    void Shutdown()
    {
        if (effect.shader) { effect.shader->Release(); }
        if (effect.constants) { effect.constants->Release(); }
        *this = {};
    }

    bool Ensure(ID3D11Device* device)
    {
        if (failed) { return false; }
        if (effect.shader && effect.constants) { return true; }
        ID3DBlob* code = nullptr;
        ID3DBlob* errors = nullptr;
        HRESULT hr = D3DCompile(desktop21::kPixelSource, sizeof(desktop21::kPixelSource) - 1, "desktop21",
                                nullptr, nullptr, "main", "ps_5_0", 0, 0, &code, &errors);
        if (errors) {
            LOG("[VIEWER21] shader: %.500s", static_cast<const char*>(errors->GetBufferPointer()));
            errors->Release();
        }
        if (SUCCEEDED(hr) && code) {
            hr = device->CreatePixelShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &effect.shader);
        }
        if (code) { code->Release(); }
        if (SUCCEEDED(hr) && effect.shader) {
            D3D11_BUFFER_DESC desc{};
            desc.ByteWidth = sizeof(desktop21::Constants);
            desc.Usage = D3D11_USAGE_DEFAULT;
            desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
            hr = device->CreateBuffer(&desc, nullptr, &effect.constants);
        }
        if (FAILED(hr) || !effect.shader || !effect.constants) {
            LOG("[VIEWER21] setup failed (0x%08lX), using original mirror", static_cast<unsigned long>(hr));
            Shutdown();
            failed = true;
            return false;
        }
        return true;
    }

    MirrorEffect* Prepare(ID3D11Device* device, ID3D11Texture2D* shown, const D3D11_TEXTURE2D_DESC& sd, const RectI& r,
                          const uipanel::EyeTan& t, float windowAspect, int eye, double now,
                          const desktop21::Quat& pose, bool held)
    {
        const auto cfg = desktop21::tuning;
        if (r.w < 2 || r.h < 2 || r.x < 0 || r.y < 0 || static_cast<unsigned>(r.x) + r.w > sd.Width ||
            static_cast<unsigned>(r.y) + r.h > sd.Height || !(windowAspect > 0.f) || !Ensure(device)) {
            Reset();
            return nullptr;
        }
        if (lastEye != eye || lastRect.x != r.x || lastRect.y != r.y || lastRect.w != r.w || lastRect.h != r.h ||
            lastFormat != sd.Format || lastAspect != windowAspect) {
            Reset();
            lastEye = eye;
            lastRect = r;
            lastFormat = sd.Format;
            lastAspect = windowAspect;
        }
        const auto picture = desktop21::FitPicture(windowAspect, cfg.wide);
        const float aspect = picture.aspect;
        desktop21::Constants cb{};
        // An unreconstructed alternate-eye image may be repeated. Do not
        // integrate the same orientation twice or invent a new blur sample.
        if (held && lastSample > 0 && now - lastSample < .100) { now = lastSample; }
        if (!viewer.Update(cb.frame, cfg, pose, now, t.l, t.r, t.u, t.d, aspect)) {
            Reset();
            return nullptr;
        }
        lastSample = now;
        cb.atlas[0] = static_cast<float>(r.x) / sd.Width;
        cb.atlas[1] = static_cast<float>(r.y) / sd.Height;
        cb.atlas[2] = static_cast<float>(r.w) / sd.Width;
        cb.atlas[3] = static_cast<float>(r.h) / sd.Height;
        cb.framing[0] = picture.scaleX;
        cb.framing[1] = picture.scaleY;
        cb.framing[2] = aspect;
        for (const auto& row : cb.frame.blur) {
            if (row[0] || row[1] || row[2]) { cb.framing[3] = 1.f; }
        }
        cb.inset[0] = .5f / r.w;
        cb.inset[1] = .5f / r.h;
        ID3D11DeviceContext* context = nullptr;
        device->GetImmediateContext(&context);
        if (!context) { Reset(); return nullptr; }
        g_motion.Attach(cb, effect, shown, eye, cfg, viewer.Continuous() && !held);
        context->UpdateSubresource(effect.constants, 0, nullptr, &cb, 0, 0);
        context->Release();
        if (!active || !viewer.Continuous()) {
            LOG("[VIEWER23] eye=%d outputAspect=%.4f pictureAspect=%.4f fit=%.4fx%.4f requestedHFov=%d "
                "effectiveHFov=%.2f smoothing=%d blur=%d level=%d",
                eye, windowAspect, aspect, picture.scaleX, picture.scaleY, cfg.fovDeg, viewer.EffectiveHFov(),
                cfg.smoothPct, cfg.blurPct, static_cast<int>(cfg.horizon));
            active = true;
        }
        return &effect;
    }
};
Monitor g_monitor;

int64_t Now()
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    if (!g_freq) {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        g_freq = f.QuadPart > 0 ? f.QuadPart : 1;
    }
    return t.QuadPart;
}

struct FindCtx { DWORD pid; HWND best; long long area; };
BOOL CALLBACK FindProc(HWND h, LPARAM lp)
{
    FindCtx* c = reinterpret_cast<FindCtx*>(lp);
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    if (pid != c->pid || !IsWindowVisible(h) || GetWindow(h, GW_OWNER) != nullptr) { return TRUE; }
    RECT r{};
    if (!GetClientRect(h, &r)) { return TRUE; }
    const long long a = static_cast<long long>(r.right - r.left) * static_cast<long long>(r.bottom - r.top);
    if (a >= c->area) { c->area = a; c->best = h; }
    return TRUE;
}

// The window, looked up again at most every kWindowEverySec (or at once when the cached handle died). nullptr = none found.
HWND Window(int64_t now)
{
    if (g_hwnd && IsWindow(g_hwnd) && now - g_hwndAt < static_cast<int64_t>(kWindowEverySec * g_freq)) { return g_hwnd; }
    g_hwndAt = now;
    FindCtx c{ GetCurrentProcessId(), nullptr, -1 };
    EnumWindows(FindProc, reinterpret_cast<LPARAM>(&c));
    if (c.best != g_hwnd && c.best) {
        char cls[64] = {};
        GetClassNameA(c.best, cls, static_cast<int>(sizeof(cls)));
        RECT r{};
        GetClientRect(c.best, &r);
        // [PROBE: DESKMIRROR] gate=mirror (or the mod menu's backdrop)  site=HEADSET  log-only=yes
        LOG("[DESKMIRROR] desktop window %s: class '%s', client %ldx%ld", g_hwndEverFound ? "CHANGED" : "found", cls,
            r.right - r.left, r.bottom - r.top);
        g_hwndEverFound = true;
    }
    g_hwnd = c.best;
    return g_hwnd;
}

ID3D11ShaderResourceView* SrvFor(ID3D11Device* dev, ID3D11Texture2D* tex, DXGI_FORMAT fmt)
{
    for (int i = 0; i < g_nSrv; ++i) {
        if (g_srv[i].tex == tex && g_srv[i].fmt == fmt) { return g_srv[i].srv; }
    }
    if (g_nSrv >= kSrvCache) {   // a new set of swapchain images (a recreated chain): start over
        for (int i = 0; i < g_nSrv; ++i) { if (g_srv[i].srv) { g_srv[i].srv->Release(); } }
        g_nSrv = 0;
    }
    D3D11_TEXTURE2D_DESC td{};
    tex->GetDesc(&td);
    D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
    sd.Format = fmt;
    sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    sd.Texture2D.MostDetailedMip = 0;
    sd.Texture2D.MipLevels = 1;
    ID3D11ShaderResourceView* srv = nullptr;
    const HRESULT hr = dev->CreateShaderResourceView(tex, &sd, &srv);
    if (FAILED(hr) || !srv) {
        LOG("[DESKMIRROR] *** the eye image's view could not be made (texture %ux%u format %d, view format %d, hr 0x%08lX) - the "
            "window is NOT refreshed from it ***", td.Width, td.Height, static_cast<int>(td.Format), static_cast<int>(fmt),
            static_cast<unsigned long>(hr));
        return nullptr;
    }
    g_srv[g_nSrv++] = SrvEntry{ tex, srv, fmt };
    return srv;
}

ID3D11RenderTargetView* RtvFor(ID3D11Device* dev, ID3D11Texture2D* mirror)
{
    if (g_rtvTex == mirror && g_rtv) { return g_rtv; }
    if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
    g_rtvTex = nullptr;
    D3D11_TEXTURE2D_DESC td{};
    mirror->GetDesc(&td);
    D3D11_RENDER_TARGET_VIEW_DESC rd{};
    rd.Format = td.Format;
    rd.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
    const HRESULT hr = dev->CreateRenderTargetView(mirror, &rd, &g_rtv);
    if (FAILED(hr) || !g_rtv) {
        LOG("[DESKMIRROR] *** the mirror texture's target view could not be made (%ux%u format %d, hr 0x%08lX) - the window is NOT "
            "refreshed ***", td.Width, td.Height, static_cast<int>(td.Format), static_cast<unsigned long>(hr));
        g_rtv = nullptr;
        return nullptr;
    }
    g_rtvTex = mirror;
    g_mirW = static_cast<float>(td.Width);
    g_mirH = static_cast<float>(td.Height);
    return g_rtv;
}

}  // namespace

float EffectiveHFov() { return g_monitor.effectiveHFov; }

void MotionBind() { g_motion.Bind(); }
void MotionScene(const float* vp) { g_motion.Scene(vp); }
void MotionComposite(void* texture)
{
    if (g_motion.Active()) { g_motion.pair.Composite(texture); }
}
void MotionSubmit(ID3D11Device* device, int eye, bool allowed, double seconds)
{
    g_motion.Submit(device, eye, allowed, seconds);
}

int Due(bool live, bool backdropDue)
{
    const int64_t now = Now();
    ++g_dueCalls;
    if (!g_reportAt) { g_reportAt = now; }
    const double since = static_cast<double>(now - g_reportAt) / static_cast<double>(g_freq);
    if (since >= kReportEverySec) {
        LOG("[DESKMIRROR] %.0f s: live draws %ld (%.1f / s, cap %d), menu backdrop draws %ld, of %ld submits | not drawn: no image held "
            "%ld, no window %ld, minimised %ld, no view %ld, no ImGui frame yet %ld, overlay not up %ld | game menu panel draws %ld, "
            "failed %ld | stabilized %ld",
            since, g_live, static_cast<double>(g_live) / since, kLivePerSec, g_backdrop, g_dueCalls, g_noSource, g_noWindow,
            g_minimised, g_noView, g_noFrame, g_notInit, g_panelDraws, g_panelFail, g_monitor.draws);
        g_monitor.draws = 0;
        if (g_motion.ctx || g_motion.binds) {
            LOG("[VIEWER21] GBuffer=%ld cameras=%ld identified=%ld copies=%ld pairs=%ld vectorDraws=%ld run=%d object=%d",
                g_motion.binds, g_motion.scenes, g_motion.identified, g_motion.copied, g_motion.pairs, g_motion.draws,
                desktop21::tuning.runPct, desktop21::tuning.objectPct);
            g_motion.binds = g_motion.scenes = g_motion.identified = g_motion.copied = g_motion.pairs = g_motion.draws = 0;
        }
        g_reportAt = now;
        g_live = g_backdrop = g_noSource = g_noWindow = g_minimised = g_noView = g_noFrame = g_notInit = 0;
        g_panelDraws = g_panelFail = 0;
        g_dueCalls = 0;
    }
    if (live) {
        return g_gate.Due(now, g_freq / kLivePerSec) ? 1 : 0;
    }
    g_monitor.Reset();
    g_gate.Reset();   // switched off: the next switch-on starts due
    return backdropDue ? 2 : 0;
}

bool Draw(ID3D11Device* device, ID3D11Texture2D* mirror, ID3D11Texture2D* shown, DXGI_FORMAT eyeFmt,
          const int rect[4], int eye, int why, const desktop21::Quat* orientation, bool held)
{
    if (!device || !mirror || why == 0) { return false; }
    if (!shown) {
        ++g_noSource;
        if (!g_saidNoSource) {
            g_saidNoSource = true;
            LOG("[DESKMIRROR] no view-%d image is held at this submit - the window keeps its last picture (counted in the 30 s line)",
                kMirrorView);
        }
        return false;
    }
    const int64_t now = Now();
    HWND h = Window(now);
    int clientW = 0, clientH = 0;
    if (!h) {
        ++g_noWindow;
        if (!g_saidNoWindow) {
            g_saidNoWindow = true;
            LOG("[DESKMIRROR] no visible desktop window of this process was found - the eye is cropped to the mirror texture's own "
                "shape instead (counted in the 30 s line)");
        }
    } else {
        RECT r{};
        if (IsIconic(h) || !GetClientRect(h, &r) || r.right - r.left <= 0 || r.bottom - r.top <= 0) {
            ++g_minimised;
            if (!g_saidMinimised) {
                g_saidMinimised = true;
                LOG("[DESKMIRROR] the desktop window is minimised (no client area) - not drawn while it is (counted in the 30 s line)");
            }
            return false;
        }
        clientW = r.right - r.left;
        clientH = r.bottom - r.top;
    }
    ID3D11RenderTargetView* rtv = RtvFor(device, mirror);
    ID3D11ShaderResourceView* srv = rtv ? SrvFor(device, shown, eyeFmt) : nullptr;
    if (!rtv || !srv) { ++g_noView; return false; }
    const float outputAspect = desktop21::PresentationAspect(clientW, clientH, static_cast<int>(g_mirW),
                                                           static_cast<int>(g_mirH), rect[2], rect[3]);
    // The engine menu and its overlay must retain the same uncropped
    // per-eye area as before. Only reframe the live desktop camera.
    const double aspect = clientH > 0 ? static_cast<double>(clientW) / clientH : outputAspect;

    uipanel::EyeTan t{};
    const bool haveTan = uipanel::GameEyeTan(eye, &t);
    const double u = haveTan ? CentreFrac(t.l, t.r) : 0.5;
    const double v = haveTan ? CentreFrac(t.u, t.d) : 0.5;
    const RectI eyeRect{ rect[0], rect[1], rect[2], rect[3] };
    const RectF c = CropToAspect(eyeRect, aspect, u, v);

    D3D11_TEXTURE2D_DESC sd{};
    shown->GetDesc(&sd);
    if (sd.Width == 0 || sd.Height == 0) { ++g_noView; return false; }
    const float uv[4] = { static_cast<float>(c.x / sd.Width), static_cast<float>(c.y / sd.Height),
                          static_cast<float>((c.x + c.w) / sd.Width), static_cast<float>((c.y + c.h) / sd.Height) };
    MirrorEffect* effect = nullptr;
    if (orientation && haveTan && why == 1 && desktop21::tuning.enabled) {
        effect = g_monitor.Prepare(device, shown, sd, eyeRect, t, outputAspect, eye,
                                   static_cast<double>(now) / g_freq, *orientation, held);
    } else {
        g_monitor.Reset();
    }
    constexpr float full[4] = {0.f, 0.f, 1.f, 1.f};
    const int rc = OverlayDrawImageToTarget(rtv, g_mirW, g_mirH, srv, effect ? full : uv, false, effect);
    if (effect && rc == 0) {
        ++g_monitor.draws;
        g_monitor.effectiveHFov = g_monitor.viewer.EffectiveHFov();
    }
    if (rc == 1) {
        ++g_notInit;
        if (!g_saidNotInit) { g_saidNotInit = true; LOG("[DESKMIRROR] the overlay is not initialised - not drawn (counted in the 30 s line)"); }
        return false;
    }
    if (rc == 2) {
        ++g_noFrame;
        if (!g_saidNoFrame) {
            g_saidNoFrame = true;
            LOG("[DESKMIRROR] no ImGui frame has run yet (the overlay's draw lists are set up by the first one: reticle or menu) - not "
                "drawn until then (counted in the 30 s line)");
        }
        return false;
    }
    if (why == 1) { ++g_live; } else { ++g_backdrop; }
    if (rect[2] > 0 && rect[3] > 0) {
        g_cropF[0] = (c.x - rect[0]) / rect[2];
        g_cropF[1] = (c.y - rect[1]) / rect[3];
        g_cropF[2] = c.w / rect[2];
        g_cropF[3] = c.h / rect[3];
        g_haveCrop = true;
    }
    if (!g_firstDraw) {
        g_firstDraw = true;
        D3D11_TEXTURE2D_DESC md{};
        mirror->GetDesc(&md);
        LOG("[DESKMIRROR] FIRST DRAW (%s): game eye %d, image %ux%u format %d viewed as %d, view-%d rect (%d,%d %dx%d) -> crop (%.1f,%.1f "
            "%.1fx%.1f), window shape %.4f, centre %.4f %.4f (%s) -> mirror %ux%u format %d; live at most %d / s",
            why == 1 ? "live" : "menu backdrop", eye, sd.Width, sd.Height, static_cast<int>(sd.Format), static_cast<int>(eyeFmt),
            kMirrorView, rect[0], rect[1], rect[2], rect[3], c.x, c.y, c.w, c.h, aspect, u, v,
            haveTan ? "the game frustum's forward point" : "rect centre - no frustum described yet", md.Width, md.Height,
            static_cast<int>(md.Format), kLivePerSec);
    }
    return true;
}

void SetFresh(ID3D11Texture2D* mirror)
{
    g_fresh = mirror;
}

void DrawPanel(ID3D11Device* device, ID3D11Texture2D* panelImage, int w, int h)
{
    // Not redrawn this submit / no crop yet / no panel image: nothing (the normal skip on submits the 60 / s clock did not take).
    if (!g_fresh || !g_haveCrop || !device || !panelImage || w <= 0 || h <= 0) { return; }
    ID3D11Texture2D* const mirror = g_fresh;
    g_fresh = nullptr;   // at most one panel draw per refreshed picture
    ID3D11RenderTargetView* rtv = RtvFor(device, mirror);
    D3D11_TEXTURE2D_DESC pd{};
    panelImage->GetDesc(&pd);
    // The panel chain is created R8G8B8A8_UNORM_SRGB (uipanel.cpp EnsureSwapchain); its images may come back TYPELESS - view as sRGB.
    ID3D11ShaderResourceView* srv = rtv ? SrvFor(device, panelImage, DXGI_FORMAT_R8G8B8A8_UNORM_SRGB) : nullptr;
    if (!rtv || !srv || pd.Width == 0 || pd.Height == 0) {
        ++g_panelFail;
        return;
    }
    // The panel image holds eye 0's pass at x 0 and eye 1's at x w (uipanel.cpp: the XR_EYE_VISIBILITY_RIGHT quad reads offset w).
    const double x = kMirrorView * static_cast<double>(w) + g_cropF[0] * w, y = g_cropF[1] * h, cw = g_cropF[2] * w, ch = g_cropF[3] * h;
    const float uv[4] = { static_cast<float>(x / pd.Width), static_cast<float>(y / pd.Height),
                          static_cast<float>((x + cw) / pd.Width), static_cast<float>((y + ch) / pd.Height) };
    const int rc = OverlayDrawImageToTarget(rtv, g_mirW, g_mirH, srv, uv, true);
    if (rc != 0) {
        ++g_panelFail;
        if (!g_saidPanelFail) {
            g_saidPanelFail = true;
            LOG("[DESKMIRROR] the menu panel could NOT be drawn into the window (overlay draw returned %d: 1 = overlay not up, 3 = no "
                "blend state) - the window shows the game without the menu (counted in the 30 s line)", rc);
        }
        return;
    }
    ++g_panelDraws;
    if (!g_firstPanel) {
        g_firstPanel = true;
        LOG("[DESKMIRROR] FIRST MENU PANEL DRAW: panel image %ux%u format %d viewed as %d, eye-%d pass %dx%d, crop (%.1f,%.1f %.1fx%.1f) "
            "-> over the window, premultiplied", pd.Width, pd.Height, static_cast<int>(pd.Format),
            static_cast<int>(DXGI_FORMAT_R8G8B8A8_UNORM_SRGB), kMirrorView, w, h, x, y, cw, ch);
    }
}

void Shutdown()
{
    g_monitor.Shutdown();
    g_motion.Stop();
    g_motion.announced = false;
    for (int i = 0; i < g_nSrv; ++i) { if (g_srv[i].srv) { g_srv[i].srv->Release(); } }
    g_nSrv = 0;
    if (g_rtv) { g_rtv->Release(); g_rtv = nullptr; }
    g_rtvTex = nullptr;
    g_hwnd = nullptr;
    g_gate.Reset();
    g_fresh = nullptr;
    g_haveCrop = false;
}

}  // namespace deskmirror
}  // namespace dlvr
