// Included in d3d9_bridge.cpp only. All samples are taken before guest dispatch.
#include "pixel_stats.h"
#include <cstdio>
#include <mutex>

namespace acpixel {
struct Surface {
    IDirect3DSurface9* p = nullptr;
    ~Surface() { if (p) p->Release(); }
};

static HRESULT sample(IDirect3DDevice9* d, IDirect3DSurface9* src,
                      const D3DSURFACE_DESC& desc, Stats& stats) {
    Layout layout;
    switch (desc.Format) {
    case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8:
    case D3DFMT_A8B8G8R8: case D3DFMT_X8B8G8R8: layout = Layout::RGB8; break;
    case D3DFMT_A2R10G10B10: case D3DFMT_A2B10G10R10: layout = Layout::RGB10; break;
    case D3DFMT_A16B16G16R16: layout = Layout::RGB16; break;
    case D3DFMT_A16B16G16R16F: layout = Layout::Half; break;
    case D3DFMT_A32B32G32R32F: layout = Layout::Float; break;
    default: return D3DERR_NOTAVAILABLE;
    }
    Surface small, sys;
    HRESULT hr = d->CreateRenderTarget(W,H,desc.Format,D3DMULTISAMPLE_NONE,0,FALSE,&small.p,nullptr);
    if (SUCCEEDED(hr)) hr = d->CreateOffscreenPlainSurface(W,H,desc.Format,D3DPOOL_SYSTEMMEM,&sys.p,nullptr);
    if (SUCCEEDED(hr)) hr = d->StretchRect(src,nullptr,small.p,nullptr,D3DTEXF_POINT);
    if (SUCCEEDED(hr)) hr = d->GetRenderTargetData(small.p,sys.p);
    D3DLOCKED_RECT lock{};
    if (SUCCEEDED(hr)) hr = sys.p->LockRect(&lock,nullptr,D3DLOCK_READONLY);
    if (FAILED(hr)) return hr;
    stats = measure(lock.pBits,lock.Pitch,layout);
    return sys.p->UnlockRect();
}

struct Probe {
    unsigned id = 0, attempts = 0, frame = 0, draw = 0, rt = 0, shader = 0;
    unsigned last = 0, bulk = 0, copies = 0, geometry = 0, effects = 0, start = 0;
    void arm(unsigned next, const char* path) {
        if (attempts >= 6 || next % 6) return;
        FILE* f = std::fopen(path,"r");
        if (!f) return;
        unsigned request = 0, first = 0;
        int n = std::fscanf(f,"%u %u",&request,&first);
        std::fclose(f);
        if (n != 2 || request <= id) return;
        unsigned count = attempts + 1;
        *this = Probe{};
        attempts = count;
        id = request;
        frame = next;
        start = first;
        acBridgeLog(4,"D3DPIXEL","D3DPIXEL id=%u frame=%u start=%u",id,frame,start);
    }

    void capture(IDirect3DDevice9* d, const char* stage, bool final, IDirect3DSwapChain9* chain = nullptr) {
        Surface src;
        HRESULT hr = !final ? d->GetRenderTarget(0,&src.p) :
            chain ? chain->GetBackBuffer(0,D3DBACKBUFFER_TYPE_MONO,&src.p) :
                    d->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&src.p);
        D3DSURFACE_DESC desc{};
        if (SUCCEEDED(hr)) hr = src.p->GetDesc(&desc);
        if (!final && SUCCEEDED(hr) && !start) {
            // Ignore small bloom intermediates and square shadow maps in auto mode.
            if (desc.Width < 480 || desc.Width * 3 < desc.Height * 4) return;
            if (bulk >= 32) { if (geometry >= 3) return; ++geometry; }
            else { if (!geometry || effects >= 3) return; ++effects; }
        }
        ++copies;
        Stats s;
        if (SUCCEEDED(hr)) hr = sample(d,src.p,desc,s);
        acBridgeLog(4,"D3DPIXEL","D3DPIXEL id=%u frame=%u n=%u %s draw=%u rt=%u psBind=%u bulk=%u %ux%u fmt=%u ms=%u hr=%08x valid=%u bad=%u mean=%.5g range=%.5g..%.5g edges=%u center=%u hash=%08x",
            id,frame,copies,stage,draw,rt,shader,bulk,desc.Width,desc.Height,unsigned(desc.Format),
            unsigned(desc.MultiSampleType),unsigned(hr),s.valid,s.bad,s.valid?s.sum/s.valid:0,
            s.valid?s.lo:0,s.valid?s.hi:0,s.edges,s.centerEdges,s.hash);
    }

    void before(IDirect3DDevice9* d, unsigned m, const uint32_t* a) {
        if (m == 107) { ++shader; return; }
        bool bind = m == 37 && !a[1], clear = m == 43 && (a[3] & 1);
        bool drawing = m >= 81 && m <= 84;
        unsigned prim = drawing ? a[m == 81 ? 3 : m == 82 ? 6 : m == 83 ? 2 : 4] : 0;
        bool quad = drawing && prim && prim <= 2 && a[1] >= D3DPT_TRIANGLELIST;
        // Manual mode brackets a specific draw and its successors, including on small RTs.
        bool boundary = start ? drawing && draw + 1 >= start :
            draw != last && (bind || clear || (quad && (bulk >= 32 || geometry)));
        if (boundary && copies < 6) {
            capture(d,bind?"preRT":clear?"preClear":quad?"preTiny":"preDraw",false);
            last = draw;
            bulk = 0;
        }
        if (bind || clear) { last = draw; bulk = 0; }
        if (bind) ++rt;
        if (drawing) { ++draw; if (prim > 2) ++bulk; }
    }
};
}

void acPixelBefore(uint32_t kind, uint32_t method, const uint32_t* a, bool present, unsigned frame) {
    static const char* path = std::getenv("AC_PIXEL_TRIGGER");
    if (!path || !*path || (!present && (kind != 2 || (method != 37 && method != 43 &&
        method != 107 && (method < 81 || method > 84))))) return;
    static acpixel::Probe probe;
    static std::mutex mu;
    std::lock_guard<std::mutex> guard(mu);
    if (probe.frame == frame) {
        if (!present) probe.before(nativeObject<IDirect3DDevice9>(a[0]),method,a);
        else {
            if (kind == 2) probe.capture(nativeObject<IDirect3DDevice9>(a[0]),"final",true);
            else {
                auto* chain = nativeObject<IDirect3DSwapChain9>(a[0]);
                IDirect3DDevice9* d = nullptr;
                if (SUCCEEDED(chain->GetDevice(&d))) {
                    probe.capture(d,"final",true,chain);
                    d->Release();
                } else acBridgeLog(4,"D3DPIXEL","D3DPIXEL frame=%u GetDevice failed",frame);
            }
            probe.frame = 0;
        }
    }
    if (present) probe.arm(frame+1,path);
}
