#pragma once
#include <d3d11.h>
#include <wrl/client.h>
#include <utility>

namespace dlvr::viewer_motion {

// Borrow the stock bootstrap's two existing render-thread notifications.
// At the GBuffer opening the outputs are already bound. At the fresh
// tonemap VP notification the same textures contain the finished eye.
// Keep input references for this interval only. The engine reuses both
// textures for the other eye and can replace them during a level change.
struct Capture {
    unsigned inputWidth = 0, inputHeight = 0;
    unsigned width = 0, height = 0;
    // Borrowed until the next Copy or Shutdown. Motion is the engine's
    // object-only delta in eye UV. Depth is the original reversed Z plane.
    ID3D11ShaderResourceView* motion = nullptr;
    ID3D11ShaderResourceView* depth = nullptr;

    bool Bind(ID3D11DeviceContext* ctx)
    {
        if (!ctx || ctx != inputContext_) { ClearInputs(); }
        if (!ctx || ctx->GetType() != D3D11_DEVICE_CONTEXT_IMMEDIATE) { return false; }
        // An unrelated MRT pass may intervene before tonemap. Replace a
        // valid candidate only as a unit, within this eye and this submit.
        Capture candidate;
        ID3D11RenderTargetView* rt[4]{};
        ID3D11DepthStencilView* ds = nullptr;
        ctx->OMGetRenderTargets(4, rt, &ds);
        // Other cameras can also bind four outputs. Check the actual resource
        // formats (RT0/1 have typed views on typeless textures), extent, mip
        // and sample layout against the 1.2.7 DLSS scene pass.
        Texture color;
        const bool match =
            candidate.Target(rt[3], DXGI_FORMAT_R16G16_FLOAT, candidate.inputMotion_) &&
            candidate.Target(rt[2], DXGI_FORMAT_R10G10B10A2_UNORM, color) &&
            candidate.Target(rt[1], DXGI_FORMAT_R8G8B8A8_TYPELESS, color) &&
            candidate.Target(rt[0], DXGI_FORMAT_R8G8B8A8_TYPELESS, color) &&
            candidate.DepthTarget(ds);
        for (auto* v : rt) { if (v) { v->Release(); } }
        if (ds) { ds->Release(); }
        if (!match) { return false; }
        inputMotion_ = candidate.inputMotion_;
        inputDepth_ = candidate.inputDepth_;
        inputWidth = candidate.inputWidth;
        inputHeight = candidate.inputHeight;
        inputContext_ = ctx;
        return true;
    }

    // Which eye is being rendered is known only at tonemap. Move the
    // candidate there, keeping the two private sets of GPU textures apart.
    bool CopyTo(ID3D11DeviceContext* ctx, Capture& out, bool needVelocity)
    {
        if (&out == this) { return Copy(ctx, needVelocity); }
        out.ClearInputs();
        out.inputMotion_ = std::move(inputMotion_);
        out.inputDepth_ = std::move(inputDepth_);
        out.inputWidth = inputWidth;
        out.inputHeight = inputHeight;
        out.inputContext_ = inputContext_;
        ClearInputs();
        return out.Copy(ctx, needVelocity);
    }

    bool Copy(ID3D11DeviceContext* ctx, bool needVelocity = true)
    {
        motion = depth = nullptr;
        width = height = 0;
        const bool ready = ctx && ctx == inputContext_ && inputMotion_ && inputDepth_ &&
                           Ensure(ctx, needVelocity);
        if (ready) {
            // Whole mip 0. The private textures have no other mips and no
            // readback. No OM, shader, viewport or sampler state changes.
            // Stereo can use depth with every motion blur slider set to
            // zero. Leave t1/t3 null unless this frame copied velocity.
            if (needVelocity && motionView_) {
                ctx->CopySubresourceRegion(motionCopy_.Get(), 0, 0, 0, 0, inputMotion_.Get(), 0, nullptr);
                motion = motionView_.Get();
            }
            ctx->CopySubresourceRegion(depthCopy_.Get(), 0, 0, 0, 0, inputDepth_.Get(), 0, nullptr);
            width = inputWidth;
            height = inputHeight;
            depth = depthView_.Get();
        }
        ClearInputs();
        return ready;
    }

    void ClearInputs()
    {
        inputContext_ = nullptr;
        inputMotion_.Reset();
        inputDepth_.Reset();
        inputWidth = inputHeight = 0;
    }

    void Shutdown()
    {
        ClearInputs();
        motion = depth = nullptr;
        width = height = 0;
        ReleaseCopies();
        cacheContext_ = nullptr;
        cacheWidth_ = cacheHeight_ = 0;
    }

private:
    using Texture = Microsoft::WRL::ComPtr<ID3D11Texture2D>;
    using View = Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>;
    Texture inputMotion_, inputDepth_, motionCopy_, depthCopy_;
    View motionView_, depthView_;
    ID3D11DeviceContext* inputContext_ = nullptr;
    ID3D11DeviceContext* cacheContext_ = nullptr;
    unsigned cacheWidth_ = 0, cacheHeight_ = 0;
    bool cacheVelocity_ = false;

    bool Resource(ID3D11View* view, DXGI_FORMAT format, Texture& out)
    {
        Microsoft::WRL::ComPtr<ID3D11Resource> r;
        view->GetResource(r.GetAddressOf());
        if (!r || FAILED(r.As(&out))) { return false; }
        D3D11_TEXTURE2D_DESC d{};
        out->GetDesc(&d);
        if (d.Format != format || !d.Width || !d.Height || d.ArraySize != 1 ||
            d.SampleDesc.Count != 1 || d.SampleDesc.Quality != 0) { return false; }
        if (!inputWidth) { inputWidth = d.Width; inputHeight = d.Height; }
        return inputWidth == d.Width && inputHeight == d.Height;
    }

    bool Target(ID3D11RenderTargetView* view, DXGI_FORMAT format, Texture& out)
    {
        if (!view) { return false; }
        D3D11_RENDER_TARGET_VIEW_DESC d{};
        view->GetDesc(&d);
        return d.ViewDimension == D3D11_RTV_DIMENSION_TEXTURE2D && !d.Texture2D.MipSlice &&
               Resource(view, format, out);
    }

    bool DepthTarget(ID3D11DepthStencilView* view)
    {
        if (!view) { return false; }
        D3D11_DEPTH_STENCIL_VIEW_DESC d{};
        view->GetDesc(&d);
        return d.ViewDimension == D3D11_DSV_DIMENSION_TEXTURE2D && !d.Texture2D.MipSlice &&
               d.Format == DXGI_FORMAT_D32_FLOAT_S8X24_UINT &&
               Resource(view, DXGI_FORMAT_R32G8X24_TYPELESS, inputDepth_);
    }

    void ReleaseCopies()
    {
        motionView_.Reset();
        depthView_.Reset();
        motionCopy_.Reset();
        depthCopy_.Reset();
    }

    bool Ensure(ID3D11DeviceContext* ctx, bool needVelocity)
    {
        // Cache failed allocations too. Don't retry a rejected format or
        // repeat a costly allocation failure on every frame.
        if (cacheContext_ == ctx && cacheWidth_ == inputWidth && cacheHeight_ == inputHeight &&
            (!needVelocity || cacheVelocity_)) {
            return depthView_ != nullptr;
        }
        ReleaseCopies();
        cacheContext_ = ctx;
        cacheWidth_ = inputWidth;
        cacheHeight_ = inputHeight;
        cacheVelocity_ = needVelocity;
        Microsoft::WRL::ComPtr<ID3D11Device> device;
        ctx->GetDevice(device.GetAddressOf());
        if (!device) { return false; }
        D3D11_TEXTURE2D_DESC d{};
        d.Width = inputWidth;
        d.Height = inputHeight;
        d.MipLevels = d.ArraySize = d.SampleDesc.Count = 1;
        d.Usage = D3D11_USAGE_DEFAULT;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SHADER_RESOURCE_VIEW_DESC srv{};
        srv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        srv.Texture2D.MipLevels = 1;
        srv.Format = DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS;
        d.Format = DXGI_FORMAT_R32G8X24_TYPELESS;
        if (FAILED(device->CreateTexture2D(&d, nullptr, &depthCopy_))) {
            d.BindFlags |= D3D11_BIND_DEPTH_STENCIL;
            if (FAILED(device->CreateTexture2D(&d, nullptr, &depthCopy_))) {
                ReleaseCopies();
                return false;
            }
        }
        if (FAILED(device->CreateShaderResourceView(depthCopy_.Get(), &srv, &depthView_))) {
            ReleaseCopies();
            return false;
        }
        // An unavailable optional vector attachment must not take away
        // the valid stereo depth scene or translational blur.
        if (needVelocity) {
            d.Format = DXGI_FORMAT_R16G16_FLOAT;
            d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            if (FAILED(device->CreateTexture2D(&d, nullptr, &motionCopy_)) ||
                FAILED(device->CreateShaderResourceView(motionCopy_.Get(), nullptr, &motionView_))) {
                motionView_.Reset();
                motionCopy_.Reset();
            }
        }
        return true;
    }
};

} // namespace dlvr::viewer_motion
