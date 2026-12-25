#include "window/surface.h"

namespace segno {

bool surface::make() {
    ComPtr<ID3D11Device> d3d;
    for (const auto type : {D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP}) // WARP: Windows' own, in software
        if (SUCCEEDED(D3D11CreateDevice(nullptr, type, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION,
                d3d.ReleaseAndGetAddressOf(), nullptr, m_d3d.ReleaseAndGetAddressOf())))
            break;
    ComPtr<IDXGIDevice1> dxgi;
    ComPtr<IDXGIAdapter> adapter;
    ComPtr<IDXGIFactory2> factory;
    if (!d3d || FAILED(d3d.As(&dxgi)) || FAILED(dxgi->GetAdapter(&adapter)) || FAILED(adapter->GetParent(IID_PPV_ARGS(&factory)))) return false;
    dxgi->SetMaximumFrameLatency(1); // the mouse is followed with one frame's delay, not three

    RECT r{};
    GetClientRect(m_window, &r);
    DXGI_SWAP_CHAIN_DESC1 d{};
    d.Width = std::max(1L, r.right);
    d.Height = std::max(1L, r.bottom);
    d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    d.SampleDesc.Count = 1;
    d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    d.BufferCount = 2;
    d.Scaling = DXGI_SCALING_NONE; // no stretched picture while the window changes its size
    d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    d.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
    if (FAILED(factory->CreateSwapChainForHwnd(d3d.Get(), m_window, &d, nullptr, nullptr, &m_swap))) return false;
    factory->MakeWindowAssociation(m_window, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES);

    ComPtr<ID2D1Factory1> d2d;
    ComPtr<ID2D1Device> device;
    return SUCCEEDED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, IID_PPV_ARGS(&d2d)))
        && SUCCEEDED(d2d->CreateDevice(dxgi.Get(), &device)) && SUCCEEDED(device->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &m_dc));
}

bool surface::fits() const {
    RECT r{};
    GetClientRect(m_window, &r);
    if (!m_target || GetDpiForWindow(m_window) != m_dpi) return false;
    const auto [w, h] = m_target->GetPixelSize();
    return w == static_cast<UINT>(r.right) && h == static_cast<UINT>(r.bottom);
}

bool surface::fit() {
    if (fits()) return true;

    // Direct3D lets go of the old buffers only when it is flushed, and before that they cannot change their size.
    m_dc->SetTarget(nullptr);
    m_target.Reset();
    m_d3d->ClearState();
    m_d3d->Flush();
    ComPtr<IDXGISurface> buffer;
    const UINT dpi = GetDpiForWindow(m_window);
    if (FAILED(m_swap->ResizeBuffers(0, 0, 0, DXGI_FORMAT_UNKNOWN, 0)) || FAILED(m_swap->GetBuffer(0, IID_PPV_ARGS(&buffer)))) return false;
    const auto density = static_cast<float>(dpi);
    if (FAILED(m_dc->CreateBitmapFromDxgiSurface(buffer.Get(),
            D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), density, density),
            &m_target)))
        return false;
    m_dc->SetDpi(density, density);
    m_dpi = dpi;
    m_size = m_target->GetSize();
    return true;
}

ID2D1DeviceContext* surface::begin() {
    RECT r{};
    GetClientRect(m_window, &r);
    if (r.right < 1 || r.bottom < 1) return nullptr;
    // Without a connected screen Windows takes no picture of a swap chain that changed its size, but it takes those of a new one.
    if (m_unseen && !fits()) drop();
    if ((!m_dc && !make()) || !fit()) {
        drop();
        return nullptr;
    }
    m_dc->SetTarget(m_target.Get());
    m_dc->BeginDraw();
    m_dc->SetTransform(D2D1::Matrix3x2F::Identity());
    return m_dc.Get();
}

bool surface::end() {
    const HRESULT drawn = m_dc->EndDraw();
    // What is not finished is not shown. Without waiting for the screen: the screen clock has done that.
    const HRESULT shown = SUCCEEDED(drawn) ? m_swap->Present(0, 0) : drawn;
    m_unseen = shown == DXGI_STATUS_OCCLUDED;
    if (SUCCEEDED(shown)) return true;
    drop();
    return false;
}

bool surface::can_be_seen() const { return !m_swap || m_swap->Present(0, DXGI_PRESENT_TEST) != DXGI_STATUS_OCCLUDED; }

void surface::drop() {
    if (m_dc) m_dc->SetTarget(nullptr);
    m_unseen = false;
    m_target.Reset();
    m_dc.Reset();
    m_swap.Reset();
    if (m_d3d) {
        m_d3d->ClearState();
        m_d3d->Flush();
    }
    m_d3d.Reset();
}

} // namespace segno
