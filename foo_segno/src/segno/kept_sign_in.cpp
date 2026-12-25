#include "segno/kept_sign_in.h"

#include <windows.h>
// after windows.h
#include <dpapi.h>
#include <objbase.h>

#include <fstream>
#include <iterator>

namespace segno {
namespace {

namespace fs = std::filesystem;

std::optional<std::string> read_file(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;
    std::string bytes(std::istreambuf_iterator<char>(in), {});
    if (in.bad()) return std::nullopt;
    return bytes;
}

// All of it or nothing, also when the power goes.
bool write_file(const fs::path& path, const std::string& bytes) {
    fs::path part = path;
    part += L".new";
    std::ofstream out(part, std::ios::binary | std::ios::trunc);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    out.close();
    if (out && MoveFileExW(part.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
    std::error_code ignored;
    fs::remove(part, ignored);
    return false;
}

template <class F>
std::optional<std::string> by_windows(F&& work, const std::string& bytes) {
    DATA_BLOB in{static_cast<DWORD>(bytes.size()), reinterpret_cast<BYTE*>(const_cast<char*>(bytes.data()))}, out{};
    if (!work(&in, &out)) return std::nullopt;
    std::string result(reinterpret_cast<const char*>(out.pbData), out.cbData);
    SecureZeroMemory(out.pbData, out.cbData);
    LocalFree(out.pbData);
    return result;
}

std::optional<std::string> opened(const std::string& kept) {
    const auto open = [](DATA_BLOB* in, DATA_BLOB* out) {
        return CryptUnprotectData(in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, out);
    };
    return by_windows(open, kept);
}

} // namespace

std::optional<std::string> kept_sign_in::read() const {
    const auto kept = read_file(sign_in());
    return kept ? opened(*kept) : std::nullopt;
}

bool kept_sign_in::write(const std::string& json) const {
    std::error_code ignored;
    fs::create_directories(m_folder, ignored);
    const auto close = [](DATA_BLOB* in, DATA_BLOB* out) {
        return CryptProtectData(in, L"Segno", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, out);
    };
    const auto kept = by_windows(close, json);
    return kept && write_file(sign_in(), *kept);
}

void kept_sign_in::remove() const {
    std::error_code ignored;
    fs::remove(sign_in(), ignored);
}

std::string kept_sign_in::install_id() const {
    std::error_code ignored;
    const auto sign_in_there = read_file(sign_in()); // one that cannot be read now, for example because a backup has it open, stays
    if (sign_in_there && !opened(*sign_in_there)) remove(); // of another computer or user
    else if (auto kept = read_file(id()); kept && !kept->empty()) return *kept;
    GUID made{};
    if (FAILED(CoCreateGuid(&made))) return {};
    wchar_t text[40]{};
    StringFromGUID2(made, text, static_cast<int>(std::size(text)));
    std::string id;
    for (const wchar_t c : std::wstring_view(text))
        if (c != L'{' && c != L'}') id += static_cast<char>(towlower(c));
    fs::create_directories(m_folder, ignored);
    write_file(this->id(), id);
    return id;
}

} // namespace segno
