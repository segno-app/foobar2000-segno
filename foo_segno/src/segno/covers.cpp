#include "segno/covers.h"

#include <segno_bridge.h>

#define NOMINMAX
#include <windows.h>
// after windows.h
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <stdexcept>

namespace segno {
namespace {

using Microsoft::WRL::ComPtr;

constexpr int at_once = 8; // as many as Segno Core loads side by side

void need(HRESULT hr) {
    if (FAILED(hr)) throw std::runtime_error("a cover cannot be read");
}

std::vector<uint32_t> decode(std::span<const uint8_t> file, int side) {
    ComPtr<IWICImagingFactory> wic;
    need(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)));
    ComPtr<IWICStream> stream;
    need(wic->CreateStream(&stream));
    need(stream->InitializeFromMemory(const_cast<BYTE*>(file.data()), static_cast<DWORD>(file.size())));
    ComPtr<IWICBitmapDecoder> decoder;
    need(wic->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &decoder));
    ComPtr<IWICBitmapFrameDecode> frame;
    need(decoder->GetFrame(0, &frame));

    // Premultiplied before it is scaled, or what is transparent leaves a seam.
    ComPtr<IWICFormatConverter> pixels;
    need(wic->CreateFormatConverter(&pixels));
    need(pixels->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom));
    UINT w = 0, h = 0;
    need(pixels->GetSize(&w, &h));
    const UINT edge = std::min(w, h);
    ComPtr<IWICBitmapClipper> middle;
    need(wic->CreateBitmapClipper(&middle));
    const auto half_beside = [&](auto whole) { return static_cast<INT>((whole - edge) / 2); };
    const WICRect square{half_beside(w), half_beside(h), static_cast<INT>(edge), static_cast<INT>(edge)};
    need(middle->Initialize(pixels.Get(), &square));
    ComPtr<IWICBitmapScaler> scaled;
    need(wic->CreateBitmapScaler(&scaled));
    const auto size = static_cast<UINT>(side);
    need(scaled->Initialize(middle.Get(), size, size, WICBitmapInterpolationModeFant));

    std::vector<uint32_t> out(static_cast<size_t>(size) * size);
    need(scaled->CopyPixels(nullptr, size * 4, static_cast<UINT>(out.size() * 4), reinterpret_cast<BYTE*>(out.data())));
    return out;
}

} // namespace

std::optional<std::vector<uint32_t>> decode_cover(std::span<const uint8_t> file, int side) {
    try {
        return decode(file, side);
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

covers::covers(std::function<bool(const cover_id&, int, bool, came)> ask, std::function<void(std::function<void()>)> later)
    : m_ask(std::move(ask)), m_later(std::move(later)) {
    // Not all of the processor: the music and the window come first.
    const unsigned workers = std::clamp(std::thread::hardware_concurrency() / 2, 1u, 4u);
    for (unsigned i = 0; i < workers; ++i) m_workers.emplace_back([this] { work(); });
}

void covers::stop() {
    m_waiting.clear();
    {
        const std::lock_guard lock(m_lock);
        m_stopped = true;
        m_files.clear();
    }
    m_more.notify_all();
    for (auto& worker : m_workers) worker.join();
    m_workers.clear();
}

void covers::find(const cover_id& id, int side, service::life life, done<pixels> then) {
    m_waiting.push_back(std::make_shared<question>(id, side, std::move(life), std::move(then)));
    // On the next turn: a page asks for all it shows in a row, and the answer must not come before this returns.
    m_later([this] { go_on(); });
}

void covers::go_on() {
    while (m_on_the_way < at_once && !m_waiting.empty()) {
        const auto q = std::move(m_waiting.back());
        m_waiting.pop_back();
        if (!q->life.expired()) send(q);
    }
}

void covers::send(std::shared_ptr<question> q) {
    ++m_on_the_way;
    const bool asked = m_ask(q->id, q->side, q->again, [this, q](int32_t status, std::vector<uint8_t> file) {
        if (status != segno_ok) return answer(q, {std::nullopt, status == segno_gone});
        q->file = std::move(file);
        {
            const std::lock_guard lock(m_lock);
            if (m_stopped) return;
            m_files.push_back(q);
        }
        m_more.notify_one();
    });
    if (!asked) answer(q, {});
}

void covers::answer(const std::shared_ptr<question>& q, segno::answer<pixels> with) {
    m_later([this, q, with = std::move(with)]() mutable {
        --m_on_the_way;
        if (const auto held = q->life.lock()) q->then(std::move(with));
        go_on();
    });
}

void covers::work() {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    while (true) {
        std::shared_ptr<question> q;
        {
            std::unique_lock lock(m_lock);
            m_more.wait(lock, [&] { return m_stopped || !m_files.empty(); });
            if (m_stopped) break;
            q = std::move(m_files.front());
            m_files.pop_front();
        }
        if (q->life.expired()) {
            answer(q, {}); // nobody hears it, but the next one may go
            continue;
        }
        auto picture = decode_cover(std::exchange(q->file, {}), q->side);
        if (picture || q->again) {
            answer(q, {std::move(picture)});
            continue;
        }
        q->again = true;
        m_later([this, q] {
            --m_on_the_way;
            send(q);
        });
    }
    if (SUCCEEDED(com)) CoUninitialize();
}

} // namespace segno
