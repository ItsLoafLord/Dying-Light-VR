// Draw the shipping desktop shader with D3D11's software device. No headset or window.
#define NOMINMAX
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "desktop21_gpu.inl"

using Microsoft::WRL::ComPtr;
using namespace dlvr::desktop21;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); std::exit(1); } } while (0)
#define DX(x) do { const HRESULT hr_=(x); if (FAILED(hr_)) { std::fprintf(stderr,"FAIL line %d: %s (0x%08lX)\n",__LINE__,#x,static_cast<unsigned long>(hr_)); std::exit(1); } } while (0)

static ComPtr<ID3DBlob> compile(const char* source, const char* target)
{
    ComPtr<ID3DBlob> code, diagnostic;
    HRESULT hr = D3DCompile(source, std::strlen(source), nullptr, nullptr, nullptr, "main", target,
                            0, 0, &code, &diagnostic);
    if (diagnostic) std::fputs(static_cast<const char*>(diagnostic->GetBufferPointer()), stderr);
    DX(hr);
    return code;
}

int main()
{
    ComPtr<ID3D11Device> dev;
    ComPtr<ID3D11DeviceContext> ctx;
    DX(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION,
                         &dev, nullptr, &ctx));
    auto vsCode = compile(R"(
        struct OutVertex { float4 position : SV_Position; float4 color : COLOR0; float2 uv : TEXCOORD0; };
        OutVertex main(uint id : SV_VertexID) {
            OutVertex v;
            v.uv = float2((id << 1) & 2, id & 2);
            v.position = float4(v.uv * float2(2, -2) + float2(-1, 1), 0, 1);
            v.color = float4(1, 1, 1, 1);
            return v;
        })", "vs_5_0");
    auto psCode = compile(kPixelSource, "ps_5_0");
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    DX(dev->CreateVertexShader(vsCode->GetBufferPointer(), vsCode->GetBufferSize(), nullptr, &vs));
    DX(dev->CreatePixelShader(psCode->GetBufferPointer(), psCode->GetBufferSize(), nullptr, &ps));

    constexpr unsigned N = 65; // one exact center pixel
    struct Pixel { unsigned char r, g, b, a; };
    std::array<Pixel, 2*N*N> pixels{};
    for (unsigned i=0; i<pixels.size(); ++i) {
        const unsigned x = i % (2*N);
        // Red in the left eye detects bleed. Two cyan lines on green expose blur.
        pixels[i] = x < N ? Pixel{255,0,0,255} : Pixel{0,255,
            static_cast<unsigned char>(x == N+4 || x == N+32 ? 255 : 0),255};
    }
    D3D11_TEXTURE2D_DESC tex{};
    tex.Width=2*N; tex.Height=N; tex.MipLevels=tex.ArraySize=tex.SampleDesc.Count=1;
    tex.Format=DXGI_FORMAT_R8G8B8A8_UNORM; tex.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA init{pixels.data(), 2*N*sizeof(Pixel), 0};
    ComPtr<ID3D11Texture2D> atlas, output, readback;
    ComPtr<ID3D11ShaderResourceView> srv;
    ComPtr<ID3D11RenderTargetView> rtv;
    DX(dev->CreateTexture2D(&tex, &init, &atlas));
    DX(dev->CreateShaderResourceView(atlas.Get(), nullptr, &srv));
    tex.Width=N; tex.BindFlags=D3D11_BIND_RENDER_TARGET;
    DX(dev->CreateTexture2D(&tex, nullptr, &output));
    DX(dev->CreateRenderTargetView(output.Get(), nullptr, &rtv));
    tex.BindFlags=0; tex.Usage=D3D11_USAGE_STAGING; tex.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    DX(dev->CreateTexture2D(&tex, nullptr, &readback));

    D3D11_BUFFER_DESC cb{};
    cb.ByteWidth=sizeof(Constants); cb.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    ComPtr<ID3D11Buffer> buffer;
    DX(dev->CreateBuffer(&cb, nullptr, &buffer));
    D3D11_SAMPLER_DESC sd{};
    sd.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.ComparisonFunc=D3D11_COMPARISON_NEVER; sd.MaxAnisotropy=1;
    ComPtr<ID3D11SamplerState> sampler;
    DX(dev->CreateSamplerState(&sd, &sampler));
    D3D11_VIEWPORT vp{0,0,N,N,0,1};
    ctx->RSSetViewports(1, &vp);
    ctx->OMSetRenderTargets(1, rtv.GetAddressOf(), nullptr);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(vs.Get(), nullptr, 0);
    ctx->PSSetShader(ps.Get(), nullptr, 0);
    ctx->PSSetShaderResources(0, 1, srv.GetAddressOf());
    ctx->PSSetSamplers(0, 1, sampler.GetAddressOf());
    ctx->PSSetConstantBuffers(0, 1, buffer.GetAddressOf());

    Constants c{{}, {.5f,0,.5f,1}, {1,1,1,0}, {.5f/N,.5f/N,0,0}};
    c.frame.ray[0][0]=c.frame.ray[0][2]=c.frame.ray[1][2]=.5f;
    c.frame.ray[1][1]=-.5f; c.frame.ray[2][2]=1.f;
    Pixel result[N][N]{};
    auto draw = [&]() {
        ctx->UpdateSubresource(buffer.Get(), 0, nullptr, &c, 0, 0);
        ctx->Draw(3, 0);
        ctx->CopyResource(readback.Get(), output.Get());
        D3D11_MAPPED_SUBRESOURCE m{};
        DX(ctx->Map(readback.Get(), 0, D3D11_MAP_READ, 0, &m));
        for (unsigned y=0; y<N; ++y)
            std::memcpy(result[y], static_cast<const char*>(m.pData)+y*m.RowPitch, sizeof(result[y]));
        ctx->Unmap(readback.Get(), 0);
        for (const auto& row : result) for (auto pixel : row) CHECK((c.stereo.enabled || pixel.r==0) && pixel.a==255);
    };
    draw();
    CHECK(result[32][4].b>=253 && result[32][32].b>=253 && result[32][5].b<=2);
    // Replay Build 22's 2496x2688 client and double-wide mirror using
    // the actual camera, fitting math and shader. The 65x65 readback
    // samples all of output UV space regardless of output pixel count.
    {
        const Constants baseline=c;
        Viewer viewer;
        const auto render = [&](int w,int h) {
            const auto fit = FitPicture(PresentationAspect(w,h,4992,2688,2496,2688),true);
            c.framing[0]=fit.scaleX;
            c.framing[1]=fit.scaleY;
            c.framing[2]=fit.aspect;
            CHECK(viewer.Update(c.frame,Settings{},{0,0,0,1},1.,.8419f,1.381f,.9657f,1.4281f,fit.aspect));
            draw();
        };
        render(2496,2688);
        for (const auto& row : result) {
            CHECK(row[0].g==0 && row[1].g==255 && row[32].g==255 && row[63].g==255 && row[64].g==0);
        }
        render(2560,1440);
        for (const auto& row : result) for (auto pixel : row) CHECK(pixel.g==255);
        c=baseline;
    }
    c.frame.ray[0][2]=.5f-.5f/N; // leftmost sample lies exactly between both eyes
    draw();
    CHECK(result[32][0].g==255);
    c.frame.ray[0][2]=.5f;
    c.framing[1]=c.framing[2]=16.f/9.f;
    draw();
    CHECK(result[13][32].g==0 && result[14][32].g==255 && result[50][32].g==255 && result[51][32].g==0);
    c.frame.blur[0][2]=4.f/N;
    c.framing[3]=1.f;
    draw();
    CHECK(result[32][4].b>30 && result[32][4].b<120 && result[32][6].b>20);
    CHECK(result[32][32].b>=253 && result[32][31].b<=2 && result[0][32].g==0);
    std::array<unsigned, N*N> object{};
    object.fill(0x00002c00u); // R16G16_FLOAT (1/16, 0)
    std::array<float, N*N> depth{};
    depth.fill(.025f); // two meters, 5 cm near plane
    tex.Usage=D3D11_USAGE_DEFAULT; tex.CPUAccessFlags=0; tex.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    ComPtr<ID3D11Texture2D> velTex, zTex;
    ComPtr<ID3D11ShaderResourceView> velSrv, zSrv;
    tex.Format=DXGI_FORMAT_R16G16_FLOAT;
    init={object.data(), N*sizeof(unsigned), 0};
    DX(dev->CreateTexture2D(&tex, &init, &velTex));
    DX(dev->CreateShaderResourceView(velTex.Get(), nullptr, &velSrv));
    tex.Format=DXGI_FORMAT_R32_FLOAT;
    init={depth.data(), N*sizeof(float), 0};
    DX(dev->CreateTexture2D(&tex, &init, &zTex));
    DX(dev->CreateShaderResourceView(zTex.Get(), nullptr, &zSrv));
    ctx->PSSetShaderResources(1, 1, velSrv.GetAddressOf());
    ctx->PSSetShaderResources(2, 1, zSrv.GetAddressOf());
    c.frame.blur[0][2]=0;
    c.framing[3]=0;
    c.motion[1]=1; c.motion[2]=.05f; c.motion[3]=1;
    c.geometry[0]=c.geometry[1]=N;
    for (unsigned i=0;i<4;++i) c.reproject[5*i]=1;
    const auto streak = [&]() {
        CHECK(result[32][4].b>30 && result[32][4].b<120 && result[32][6].b>20);
        CHECK(result[32][32].b>=253 && result[32][31].b<=2);
    };
    const auto sharp = [&]() { CHECK(result[32][4].b>=253 && result[32][6].b<=2); };
    draw(); streak(); // isolated object motion
    c.motion[3]=0; draw(); sharp(); // stale inputs
    c.motion[3]=1; c.motion[1]=0; draw(); sharp();
    c.motion[0]=1; c.reproject[3]=.1f; draw(); sharp(); // depth-independent motion cancels
    c.reproject[3]=0; c.reproject[2]=-2.f*(4.f/N)/.025f;
    draw(); streak(); // camera translation alone
    c.reproject[2]=0; c.reproject[14]=((28.f/24.f)-1.f)/.025f;
    draw(); streak(); // forward travel, radial streak
    c.reproject[14]=0; c.motion[0]=0; c.motion[1]=1;
    depth.fill(.1f);
    ctx->UpdateSubresource(zTex.Get(), 0, nullptr, depth.data(), N*sizeof(float), 0);
    draw(); sharp(); // suppress near objects
    depth[32*N+4]=.025f;
    ctx->UpdateSubresource(zTex.Get(), 0, nullptr, depth.data(), N*sizeof(float), 0);
    draw(); sharp(); // no cross-silhouette taps
    // Move the sharp point to a peripheral cyan line, with a hard edge.
    // The previous center must now streak. The image itself stays fixed.
    depth.fill(.025f);
    ctx->UpdateSubresource(zTex.Get(), 0, nullptr, depth.data(), N*sizeof(float), 0);
    c.focus[0] = 4.5f/N;
    c.focus[2] = .06f;
    c.focus[3] = 0;
    draw(); sharp();
    CHECK(result[32][32].b>30 && result[32][32].b<120 && result[32][34].b>20);
    CHECK(result[22][4].b<120); // the Y coordinate is in the framed picture
    c.focus[1] = .5f - (10.f/N)*c.framing[1];
    draw();
    CHECK(result[22][4].b>=253 && result[32][4].b<120);
    c.focus[2] = 0;
    draw();
    CHECK(result[22][4].b<120); // no protected radius, including at the focal point

    // A real pair of asymmetric projections. Center rays at infinity
    // land on columns 38 and 26. For a 52 cm plane the baseline places
    // the same feature two more pixels outwards in each eye.
    constexpr float outer=1.f+12.f/N, inner=1.f-12.f/N;
    constexpr float fov[2][4]={{outer,inner,1,1},{inner,outer,1,1}};
    dlvr::viewer_motion::Projection cameras[2];
    for (int i=0;i<2;++i) {
        const float vp[16]={1,0,i ? -12.f/N : 12.f/N,i ? -.032f : .032f,
                           0,1,0,0, 0,0,0,.05f, 0,0,1,0};
        CHECK(dlvr::viewer_motion::Identify(cameras[i],vp,N,N,fov));
    }
    c = {};
    CHECK(BuildStereo(c.stereo,cameras[0],cameras[1],fov));
    c.frame.ray[0][0]=.5f/outer;
    c.frame.ray[0][2]=c.frame.ray[1][2]=.5f;
    c.frame.ray[1][1]=-.5f;
    c.frame.ray[2][2]=1;
    c.framing[0]=c.framing[1]=c.framing[2]=1;
    c.inset[0]=c.inset[1]=.5f/N;
    c.atlas[0]=c.atlas[2]=c.leftAtlas[2]=.5f;
    c.atlas[3]=c.leftAtlas[3]=1;
    c.geometry[0]=c.geometry[1]=c.leftGeometry[0]=c.leftGeometry[1]=N;
    c.motion[2]=.05f;
    for (unsigned i=0;i<pixels.size();++i) {
        const unsigned x=i%(2*N);
        pixels[i]=x<N ? Pixel{255,0,static_cast<unsigned char>(x==40 ? 255 : 0),255} :
                        Pixel{0,255,static_cast<unsigned char>(x==N+24 ? 255 : 0),255};
    }
    ctx->UpdateSubresource(atlas.Get(),0,nullptr,pixels.data(),2*N*sizeof(Pixel),0);
    std::array<float,N*N> leftZ{};
    leftZ.fill(.05f/.52f);
    depth = leftZ;
    ctx->UpdateSubresource(zTex.Get(),0,nullptr,depth.data(),N*sizeof(float),0);
    ComPtr<ID3D11Texture2D> lTex;
    ComPtr<ID3D11ShaderResourceView> lSrv;
    init={leftZ.data(),N*sizeof(float),0};
    DX(dev->CreateTexture2D(&tex,&init,&lTex));
    DX(dev->CreateShaderResourceView(lTex.Get(),nullptr,&lSrv));
    ctx->PSSetShaderResources(4,1,lSrv.GetAddressOf());
    draw();
    for (const auto& row : result) {
        CHECK(row[0].r==255 && row[0].g==0 && row[64].r==0 && row[64].g==255);
        for (unsigned x=0;x<N;++x) CHECK(x==32 ? row[x].b>=252 : row[x].b<=3);
    }
    // Left eye sees a nearby foreground surface absent from the right.
    depth.fill(.005f);
    ctx->UpdateSubresource(zTex.Get(),0,nullptr,depth.data(),N*sizeof(float),0);
    draw();
    CHECK(result[32][32].r==255 && result[32][32].g==0 && result[32][32].b>=252);
    // A displaced hit that lands behind a different surface cannot be
    // projected back consistently. Choose the valid opposite ray.
    for (unsigned y=0;y<N;++y) leftZ[y*N+40]=.005f;
    ctx->UpdateSubresource(lTex.Get(),0,nullptr,leftZ.data(),N*sizeof(float),0);
    draw();
    CHECK(result[32][32].g==255 && result[32][32].r==0);
    // Distant, matching depths feather only within the transition.
    leftZ=depth;
    ctx->UpdateSubresource(lTex.Get(),0,nullptr,leftZ.data(),N*sizeof(float),0);
    draw();
    bool feathered=false;
    for (const auto& pixel : result[32]) if (pixel.r>15 && pixel.g>15) feathered=true;
    CHECK(feathered && result[32][32].g==255 && result[32][32].r==0);

    // Right RT3 is stationary. Only the left eye's peripheral line moves.
    object.fill(0);
    ctx->UpdateSubresource(velTex.Get(),0,nullptr,object.data(),N*sizeof(unsigned),0);
    object.fill(0x00002c00u);
    tex.Format=DXGI_FORMAT_R16G16_FLOAT;
    init={object.data(),N*sizeof(unsigned),0};
    ComPtr<ID3D11Texture2D> lvTex;
    ComPtr<ID3D11ShaderResourceView> lvSrv;
    DX(dev->CreateTexture2D(&tex,&init,&lvTex));
    DX(dev->CreateShaderResourceView(lvTex.Get(),nullptr,&lvSrv));
    ctx->PSSetShaderResources(3,1,lvSrv.GetAddressOf());
    for (unsigned i=0;i<pixels.size();++i) {
        const unsigned x=i%(2*N);
        pixels[i].b=(x==10 || x==N+54) ? 255 : 0;
    }
    ctx->UpdateSubresource(atlas.Get(),0,nullptr,pixels.data(),2*N*sizeof(Pixel),0);
    c.motion[1]=c.motion[3]=1;
    c.focus[2]=c.focus[3]=0;
    draw();
    CHECK(result[32][4].b<130 && result[32][6].b>15);
    CHECK(result[32][60].b>190 && result[32][58].b==0);
    std::puts("Desktop WARP passed stereo coverage, near and disocclusion, per-eye motion, focal point, bars and mono fallback.");
}
