#pragma once

#include "draw/d2d.h"
#include "test.h"

#include <d3d11.h>

// A picture in memory, drawn by Windows' software device, so that it is the same on every machine.
struct sheet {
    template <class T>
    using ComPtr = segno::ComPtr<T>;
    ComPtr<ID2D1DeviceContext> dc;
    ComPtr<ID2D1Bitmap1> target, copy;
    D2D1_MAPPED_RECT seen{};

    sheet(UINT w, UINT h) {
        ComPtr<ID3D11Device> d3d;
        ComPtr<IDXGIDevice> dxgi;
        ComPtr<ID2D1Factory1> factory;
        ComPtr<ID2D1Device> device;
        D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION, &d3d, nullptr, nullptr);
        d3d.As(&dxgi);
        D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, IID_PPV_ARGS(&factory));
        factory->CreateDevice(dxgi.Get(), &device);
        device->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc);
        const auto format = D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
        dc->CreateBitmap({w, h}, nullptr, 0, D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, format), &target);
        dc->CreateBitmap({w, h}, nullptr, 0, D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, format), &copy);
        dc->SetTarget(target.Get());
    }
    template <class F>
    void draw(F f) {
        if (seen.bits) copy->Unmap();
        dc->BeginDraw();
        dc->Clear();
        f();
        CHECK(SUCCEEDED(dc->EndDraw()));
        copy->CopyFromBitmap(nullptr, target.Get(), nullptr);
        copy->Map(D2D1_MAP_OPTIONS_READ, &seen);
    }
    int red(int x, int y) const { return seen.bits[y * seen.pitch + x * 4 + 2]; }
    int green(int x, int y) const { return seen.bits[y * seen.pitch + x * 4 + 1]; }
};
