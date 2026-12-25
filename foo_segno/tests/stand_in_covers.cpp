#include "draw/d2d.h"
#include "stand_in.h"

#include <d2d1svg.h>
#include <d3d11.h>
#include <shlwapi.h>

#include <filesystem>

#pragma comment(lib, "shlwapi.lib")

using namespace segno;

// Direct2D draws the pictures itself.
static ComPtr<ID2D1DeviceContext5> software_device() {
    ComPtr<ID3D11Device> d3d;
    ComPtr<IDXGIDevice> dxgi;
    ComPtr<ID2D1Factory6> factory;
    ComPtr<ID2D1Device5> device;
    ComPtr<ID2D1DeviceContext5> made;
    D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION, &d3d, nullptr, nullptr);
    d3d.As(&dxgi);
    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, IID_PPV_ARGS(&factory));
    factory->CreateDevice(dxgi.Get(), &device);
    device->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &made);
    return made;
}

std::vector<uint32_t> invented_cover(const std::string& name, int side) {
    static const ComPtr<ID2D1DeviceContext5> dc = software_device();
    wchar_t program[MAX_PATH]{};
    GetModuleFileNameW(nullptr, program, MAX_PATH);
    const auto repo = std::filesystem::path(program).parent_path().parent_path().parent_path(); // from out, Release or Debug
    const auto file = repo / "foo_segno" / "tests" / "covers" / (name + ".svg");
    ComPtr<IStream> text;
    ComPtr<ID2D1SvgDocument> picture;
    if (FAILED(SHCreateStreamOnFileEx(file.c_str(), STGM_READ, 0, FALSE, nullptr, &text))) return {};
    const auto wide = static_cast<UINT32>(side);
    if (FAILED(dc->CreateSvgDocument(text.Get(), {static_cast<float>(side), static_cast<float>(side)}, &picture))) return {};
    ComPtr<ID2D1Bitmap1> target, copy;
    const auto format = D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
    dc->CreateBitmap({wide, wide}, nullptr, 0, D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, format), &target);
    dc->CreateBitmap({wide, wide}, nullptr, 0, D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, format), &copy);
    dc->SetTarget(target.Get());
    dc->BeginDraw();
    dc->Clear();
    dc->DrawSvgDocument(picture.Get());
    if (FAILED(dc->EndDraw())) return {};
    copy->CopyFromBitmap(nullptr, target.Get(), nullptr);
    D2D1_MAPPED_RECT bits{};
    if (FAILED(copy->Map(D2D1_MAP_OPTIONS_READ, &bits))) return {};
    std::vector<uint32_t> pixels(size_t{wide} * wide);
    for (size_t y = 0; y < wide; ++y) memcpy(pixels.data() + y * wide, bits.bits + y * bits.pitch, size_t{wide} * 4);
    copy->Unmap();
    return pixels;
}
