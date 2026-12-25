#pragma once

#include "draw/d2d.h"

#include <d3d11_1.h>
#include <dxgi1_3.h>

namespace segno {

// What a window shows, as a Direct2D context: Direct3D 11 and a flip swap chain. It makes its device when it is first needed, and
// again after the graphics card was lost; it follows the window's size and scaling.
//
// UI thread only. Lives as long as the window.
class surface {
public:
    explicit surface(HWND window) : m_window(window) {}
    ~surface() { drop(); }
    surface(const surface&) = delete;
    surface& operator=(const surface&) = delete;

    // The context to draw into, or null when nothing can be drawn now. What was made with another context is of no use with it.
    ID2D1DeviceContext* begin();
    // Shows what was drawn. False: the device was lost and is gone; draw all of it again.
    bool end();

    // The window's size in logical pixels, as of the last begin().
    D2D1_SIZE_F size() const { return m_size; }
    // The last picture reached no screen, for example because the session is locked.
    bool unseen() const { return m_unseen; }
    bool can_be_seen() const; // asks again, without drawing

    // Lets go of the device. The last context may still be held, but is of no use any more.
    void drop();

private:
    bool make();
    bool fit(); // gives the buffers the window's size
    bool fits() const;

    const HWND m_window;
    ComPtr<ID3D11DeviceContext> m_d3d;
    ComPtr<IDXGISwapChain1> m_swap;
    ComPtr<ID2D1DeviceContext> m_dc;
    ComPtr<ID2D1Bitmap1> m_target;
    D2D1_SIZE_F m_size{};
    UINT m_dpi = 0;
    bool m_unseen = false;
};

} // namespace segno
