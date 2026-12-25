#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace segno {

// The files of the component's folder in foobar2000's profile that say who is signed in and which computer this is. UI thread.
//
// The sign-in is encrypted by Windows (DPAPI) for this user on this computer, so in a copied profile it says nothing (FB-SES-04).
class kept_sign_in {
public:
    explicit kept_sign_in(std::filesystem::path folder) : m_folder(std::move(folder)) {}

    std::optional<std::string> read() const; // the JSON that segno_start takes
    bool write(const std::string& json) const; // false: Windows could not, and nothing is kept
    void remove() const;

    // Made once and then kept, also over a sign-out (REQ-SES-05). A profile that came from another computer gets one of its own, or two
    // computers would be the same device for Segno.
    std::string install_id() const;

private:
    std::filesystem::path sign_in() const { return m_folder / L"sign-in"; }
    std::filesystem::path id() const { return m_folder / L"install-id"; }
    std::filesystem::path m_folder;
};

} // namespace segno
