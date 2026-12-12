// Synthetic host test. Real DXVK surfaces and readbacks, no game or guest memory.
#include <d3d9.h>
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <string>
extern "C" IDirect3D9* Direct3DCreate9(UINT);
extern "C" void* dxvkCreateTestWindow();
extern "C" void dxvkAndroidSetWindow(void*);
extern "C" HWND dxvkAndroidGetWindowHandle();
static std::string logLines;
static int acBridgeLog(int, const char*, const char* fmt, ...) {
    char line[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(line,sizeof line,fmt,args);
    va_end(args);
    puts(line);
    logLines += line;
    return 0;
}
template<class T> T* nativeObject(uint32_t) { std::abort(); }
#include "../../gfx/d3d9/pixel_probe.inl"

int main() {
    using namespace acpixel;
    Probe trigger;
    for (unsigned i = 1; i <= 7; ++i) {
        FILE* f = std::fopen("probe.request","w");
        assert(f);
        std::fprintf(f,"%u 3\n",i);
        std::fclose(f);
        trigger.arm(6*i,"probe.request");
        assert(trigger.attempts == (i > 6 ? 6 : i));
        trigger.arm(6*i,"probe.request");
        assert(trigger.attempts == (i > 6 ? 6 : i));
    }
    assert(trigger.id == 6 && trigger.frame == 36 && trigger.start == 3);
    std::remove("probe.request");
    uint16_t data[H][W+1][4]{};
    data[1][3][2] = 0x7e00;
    data[2][3][3] = 0x7c00;
    data[3][3][0] = 0x4000;
    auto s = measure(data,sizeof data[0],Layout::Half);
    assert(s.bad == 1 && s.valid == W*H-1 && s.hi > 0.66 && s.edges == 2);
    auto window = dxvkCreateTestWindow();
    assert(window);
    dxvkAndroidSetWindow(window);
    auto api = Direct3DCreate9(D3D_SDK_VERSION);
    assert(api);
    D3DPRESENT_PARAMETERS pp{};
    pp.hDeviceWindow = dxvkAndroidGetWindowHandle();
    pp.Windowed = TRUE;
    pp.BackBufferWidth = 640;
    pp.BackBufferHeight = 360;
    pp.BackBufferFormat = D3DFMT_X8R8G8B8;
    pp.BackBufferCount = 1;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    IDirect3DDevice9* d = nullptr;
    assert(SUCCEEDED(api->CreateDevice(0,D3DDEVTYPE_HAL,pp.hDeviceWindow,D3DCREATE_HARDWARE_VERTEXPROCESSING,&pp,&d)));
    {
        Surface bb, hdr;
        assert(SUCCEEDED(d->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&bb.p)));
        assert(SUCCEEDED(d->CreateRenderTarget(640,360,D3DFMT_A16B16G16R16F,D3DMULTISAMPLE_NONE,0,FALSE,&hdr.p,nullptr)));
        assert(SUCCEEDED(d->BeginScene()));
        assert(SUCCEEDED(d->Clear(0,nullptr,D3DCLEAR_TARGET,0xff808080,1,0)));
        assert(SUCCEEDED(d->SetRenderTarget(0,hdr.p)));
        assert(SUCCEEDED(d->Clear(0,nullptr,D3DCLEAR_TARGET,0xff000000,1,0)));
        D3DRECT halfRect{0,0,320,360};
        assert(SUCCEEDED(d->Clear(1,&halfRect,D3DCLEAR_TARGET,0xffffffff,1,0)));
        Probe p;
        p.frame = 1;
        uint32_t a[7] = {0,D3DPT_TRIANGLELIST,0,100};
        for (int i = 0; i < 32; ++i) p.before(d,81,a);
        a[3] = 2;
        p.before(d,81,a);
        assert(logLines.find("preTiny draw=32") != std::string::npos);
        assert(logLines.find("edges=36 center=18") != std::string::npos);
        logLines.clear();
        p.capture(d,"final",true);
        assert(logLines.find("valid=2304 bad=0 mean=0.50196") != std::string::npos);
        assert(logLines.find("edges=0 center=0") != std::string::npos);
        for (int i = 0; i < 10; ++i) trigger.before(d,81,a);
        assert(trigger.copies == 6 && logLines.find("preTiny draw=2 ") != std::string::npos);
        Surface bound;
        assert(SUCCEEDED(d->GetRenderTarget(0,&bound.p)) && bound.p == hdr.p);
        assert(SUCCEEDED(d->SetRenderTarget(0,bb.p)));
        assert(SUCCEEDED(d->EndScene()));
        assert(SUCCEEDED(d->Present(nullptr,nullptr,nullptr,nullptr)));
    }
    d->Release();
    api->Release();
}
