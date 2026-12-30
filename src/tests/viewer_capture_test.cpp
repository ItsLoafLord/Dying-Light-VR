// Replay the stock bootstrap's GBuffer-open and tonemap notifications with
// the 1.2.7 attachment formats on a software D3D11 device.
#define NOMINMAX
#include "viewer_stream.h"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

using Microsoft::WRL::ComPtr;
using dlvr::viewer_motion::Capture;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)
#define DX(x) do { HRESULT result = (x); if (FAILED(result)) { std::fprintf(stderr, "FAIL line %d: %s (0x%08lX)\n", __LINE__, #x, static_cast<unsigned long>(result)); std::exit(1); } } while (0)

struct Scene {
    ComPtr<ID3D11RenderTargetView> colors[4];
    ComPtr<ID3D11DepthStencilView> depth;

    Scene(ID3D11Device* dev, unsigned width, unsigned height)
    {
        D3D11_TEXTURE2D_DESC d{};
        d.Width = width;
        d.Height = height;
        d.ArraySize = d.MipLevels = d.SampleDesc.Count = 1;
        d.BindFlags = D3D11_BIND_RENDER_TARGET;
        for (unsigned i = 0; i < 4; ++i) {
            d.Format = i < 2 ? DXGI_FORMAT_R8G8B8A8_TYPELESS :
                       i == 2 ? DXGI_FORMAT_R10G10B10A2_UNORM : DXGI_FORMAT_R16G16_FLOAT;
            ComPtr<ID3D11Texture2D> tex;
            DX(dev->CreateTexture2D(&d, nullptr, &tex));
            D3D11_RENDER_TARGET_VIEW_DESC r{};
            r.Format = i < 2 ? DXGI_FORMAT_R8G8B8A8_UNORM : d.Format;
            r.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
            DX(dev->CreateRenderTargetView(tex.Get(), &r, &colors[i]));
        }
        d.Format = DXGI_FORMAT_R32G8X24_TYPELESS;
        d.BindFlags = D3D11_BIND_DEPTH_STENCIL;
        ComPtr<ID3D11Texture2D> tex;
        DX(dev->CreateTexture2D(&d, nullptr, &tex));
        D3D11_DEPTH_STENCIL_VIEW_DESC z{};
        z.Format = DXGI_FORMAT_D32_FLOAT_S8X24_UINT;
        z.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
        DX(dev->CreateDepthStencilView(tex.Get(), &z, &depth));
    }

    void Bind(ID3D11DeviceContext* ctx, bool swap = false, bool withDepth = true)
    {
        ID3D11RenderTargetView* rt[4] = {colors[0].Get(), colors[1].Get(), colors[swap ? 3 : 2].Get(),
                                        colors[swap ? 2 : 3].Get()};
        ctx->OMSetRenderTargets(4, rt, withDepth ? depth.Get() : nullptr);
    }

    void Paint(ID3D11DeviceContext* ctx, float x, float y, float z)
    {
        const float rg[4] = {x, y, 0, 0};
        ctx->ClearRenderTargetView(colors[3].Get(), rg);
        ctx->ClearDepthStencilView(depth.Get(), D3D11_CLEAR_DEPTH, z, 0);
    }
};

// Only the test reads back. Check the last texel to catch partial copies.
static void Verify(ID3D11Device* dev, ID3D11DeviceContext* ctx, ID3D11ShaderResourceView* view,
                   DXGI_FORMAT expected, const void* bytes)
{
    CHECK(view);
    D3D11_SHADER_RESOURCE_VIEW_DESC srv{};
    view->GetDesc(&srv);
    CHECK(srv.Format == expected && srv.ViewDimension == D3D11_SRV_DIMENSION_TEXTURE2D);
    ComPtr<ID3D11Resource> src;
    view->GetResource(&src);
    ComPtr<ID3D11Texture2D> texture;
    DX(src.As(&texture));
    D3D11_TEXTURE2D_DESC d{};
    texture->GetDesc(&d);
    d.Usage = D3D11_USAGE_STAGING;
    d.BindFlags = 0;
    d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> staging;
    DX(dev->CreateTexture2D(&d, nullptr, &staging));
    ctx->CopyResource(staging.Get(), texture.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    DX(ctx->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped));
    const unsigned stride = expected == DXGI_FORMAT_R16G16_FLOAT ? 4 : 8;
    const auto* pixel = static_cast<const unsigned char*>(mapped.pData) +
                        (d.Height - 1) * mapped.RowPitch + (d.Width - 1) * stride;
    CHECK(std::memcmp(pixel, bytes, 4) == 0);
    ctx->Unmap(staging.Get(), 0);
}

// Use the shipping stream and actual GBuffer formats, including when
// two eyes successively overwrite one set of engine attachments.
static void CheckStream(ID3D11Device* dev, ID3D11DeviceContext* ctx)
{
    dlvr::deskmirror::MotionStream stream;
    Scene scene(dev, 64, 48);
    struct { ID3D11ShaderResourceView* inputs[4]{}; } effect;
    ComPtr<ID3D11Texture2D> atlas;
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = 128;
    desc.Height = 48;
    desc.ArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    DX(dev->CreateTexture2D(&desc, nullptr, &atlas));
    constexpr float optics[2][4] = {{1.381f,.8419f,.9657f,1.4281f},
                                     {.8419f,1.381f,.9657f,1.4281f}};
    const auto pass = [&](int eye) {
        const auto& f = optics[eye];
        const float sx = 2.f/(f[0]+f[1]), sy = 2.f/(f[2]+f[3]);
        const float cx = (f[0]-f[1])/(f[0]+f[1]), cy = (f[3]-f[2])/(f[2]+f[3]);
        const float vp[16] = {sx,0,cx,sx*(eye ? -.032f : .032f),
                              0,sy,cy,0, 0,0,0,.05f, 0,0,1,0};
        scene.Bind(ctx);
        stream.Bind();
        if (eye) { scene.Paint(ctx, -.5f, .25f, .75f); }
        else { scene.Paint(ctx, .25f, -.5f, .125f); }
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
        stream.Scene(vp, optics);
        if (stream.Active()) { stream.pair.Composite(atlas.Get()); }
    };
    dlvr::desktop21::Settings cfg;
    dlvr::desktop21::Constants cb{};
    const auto attach = [&](bool stereo, bool continuous) {
        cb = {};
        cb.stereo.enabled = stereo ? 1.f : 0.f;
        stream.Attach(cb, effect, atlas.Get(), 1, cfg, continuous);
    };
    const float z1 = .125f, z2 = .75f;
    const std::uint16_t first[] = {0x3400, 0xb800}, second[] = {0xb800, 0x3400};
    cfg.runPct = cfg.objectPct = 0;
    stream.Submit(dev, 1, true, 1., true, false);
    pass(1);
    pass(0);
    stream.Submit(dev, 1, true, 1.01, true, false);
    CHECK(stream.StereoReady(atlas.Get()) && !stream.StereoReady(nullptr));
    CHECK(stream.projection[0].eye == 0 && stream.projection[1].eye == 1);
    attach(true, false);
    CHECK(cb.stereo.enabled == 1.f && cb.motion[2] > 0 && !cb.motion[3]);
    CHECK(cb.geometry[0] == 64 && cb.leftGeometry[1] == 48 && stream.copied == 2);
    CHECK(!effect.inputs[0] && !effect.inputs[2] && effect.inputs[1] != effect.inputs[3]);
    Verify(dev, ctx, effect.inputs[1], DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS, &z2);
    Verify(dev, ctx, effect.inputs[3], DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS, &z1);

    cfg.runPct = 50;
    cfg.objectPct = 30;
    pass(0);
    pass(1);
    stream.Submit(dev, 1, true, 1.02, true, true);
    attach(true, true);
    CHECK(cb.motion[0] > 0 && !cb.motion[1] && cb.motion[3] && !effect.inputs[0] && !effect.inputs[2]);
    pass(0);
    pass(1);
    stream.Submit(dev, 1, true, 1.03, true, true);
    attach(true, true);
    CHECK(cb.motion[0] > 0 && cb.motion[1] > 0 && cb.motion[3] && effect.inputs[0] != effect.inputs[2]);
    CHECK(cb.reproject[0] > .999f && cb.leftReproject[0] > .999f);
    Verify(dev, ctx, effect.inputs[0], DXGI_FORMAT_R16G16_FLOAT, second);
    Verify(dev, ctx, effect.inputs[1], DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS, &z2);
    Verify(dev, ctx, effect.inputs[2], DXGI_FORMAT_R16G16_FLOAT, first);
    Verify(dev, ctx, effect.inputs[3], DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS, &z1);

    pass(1);
    stream.Submit(dev, 1, true, 1.04, true, true); // only one fresh depth
    CHECK(!stream.StereoReady(atlas.Get()));
    attach(true, true);
    CHECK(!cb.stereo.enabled && !cb.motion[3]);
    for (auto* view : effect.inputs) { CHECK(!view); }
    pass(0);
    pass(1);
    stream.Submit(dev, 1, true, 1.05, true, true);
    CHECK(stream.StereoReady(atlas.Get()));
    attach(true, true);
    CHECK(cb.stereo.enabled && !cb.motion[3]); // no history across gap
    pass(0);
    pass(1);
    pass(1);
    stream.Submit(dev, 1, true, 1.06, true, true);
    CHECK(!stream.StereoReady(atlas.Get())); // repeated eye
    stream.Submit(dev, 1, true, 1.07, false, true);
    const auto oldCopies = stream.copied;
    for (int n = 1; n <= 2; ++n) {
        pass(0);
        pass(1);
        stream.Submit(dev, 1, true, 1.07+.01*n, false, true);
        CHECK(!stream.StereoReady(atlas.Get()) && stream.copied == oldCopies+n);
    }
    attach(false, true);
    CHECK(cb.motion[3] && effect.inputs[0] && effect.inputs[1] && !effect.inputs[2] && !effect.inputs[3]);
    stream.Submit(dev, 1, false, 1.10, false, false);
    pass(0);
    pass(1);
    CHECK(!stream.Active() && stream.copied == oldCopies+2);
    stream.Stop();
}

int main()
{
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    DX(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION,
                         &dev, nullptr, &ctx));
    CheckStream(dev.Get(), ctx.Get());
    Capture cap;
    CHECK(!cap.Bind(nullptr) && !cap.Copy(ctx.Get()));
    CHECK(!cap.Bind(ctx.Get()));
    for (unsigned w : {64u, 96u}) {
        Scene scene(dev.Get(), w, 48);
        scene.Bind(ctx.Get());
        CHECK(cap.Bind(ctx.Get()) && cap.inputWidth == w && cap.inputHeight == 48);
        scene.Paint(ctx.Get(), .25f, -.5f, .125f);
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
        CHECK(cap.Copy(ctx.Get()));
        CHECK(!cap.inputWidth && !cap.inputHeight && cap.width == w && cap.height == 48);
        auto* savedMotion = cap.motion;
        auto* savedDepth = cap.depth;

        // Render the other eye into the very same source attachments.
        scene.Bind(ctx.Get());
        CHECK(cap.Bind(ctx.Get()));
        scene.Paint(ctx.Get(), -.5f, .25f, .75f);
        const std::uint16_t first[] = {0x3400, 0xb800}, second[] = {0xb800, 0x3400};
        const float z1 = .125f, z2 = .75f;
        Verify(dev.Get(), ctx.Get(), cap.motion, DXGI_FORMAT_R16G16_FLOAT, first);
        Verify(dev.Get(), ctx.Get(), cap.depth, DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS, &z1);
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
        CHECK(cap.Copy(ctx.Get()) && cap.motion == savedMotion && cap.depth == savedDepth);
        Verify(dev.Get(), ctx.Get(), cap.motion, DXGI_FORMAT_R16G16_FLOAT, second);
        Verify(dev.Get(), ctx.Get(), cap.depth, DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS, &z2);
        CHECK(!cap.Copy(ctx.Get()) && !cap.motion && !cap.depth && !cap.width && !cap.height);

        scene.Bind(ctx.Get());
        CHECK(cap.Bind(ctx.Get()));
        scene.Bind(ctx.Get(), true);
        CHECK(!cap.Bind(ctx.Get()) && cap.Copy(ctx.Get())); // intervening non-scene MRT
        CHECK(!cap.Bind(ctx.Get()) && !cap.Copy(ctx.Get())); // cannot reuse after tonemap
        scene.Bind(ctx.Get(), false, false);
        CHECK(!cap.Bind(ctx.Get()));
        scene.Bind(ctx.Get());
        CHECK(cap.Bind(ctx.Get()));
        cap.ClearInputs();
        CHECK(!cap.Copy(ctx.Get()));
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
    }
    cap.Shutdown();
    cap.Shutdown();
    CHECK(!cap.motion && !cap.depth && !cap.width && !cap.inputWidth);
    std::puts("WARP: dual depth, velocity, mono fallback, stale rejection, isolation and resize passed.");
}
