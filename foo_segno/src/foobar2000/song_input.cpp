#include "foobar2000/song_path.h"
#include "foobar2000/the_service.h"
#include "segno/text.h"

#pragma warning(disable : 4702) // unreachable: what the SDK's templates do after our retag(), which only throws
#include <foobar2000/SDK/foobar2000.h>

#include <charconv>

// Segno's songs for foobar2000: a file system on the core's streams, and an input that lets one of foobar2000's own decoders read them.

namespace {

constexpr std::string_view scheme = "segno://";

// Ends a wait of foobar2000's when it does not want the work any more.
template <class F>
auto until_aborted(abort_callback& abort, std::function<void()> ends, F&& work) {
    abort.check();
    const fb2k::abort_notify notify(abort, std::move(ends));
    return work();
}

// The bytes of a song. One thread at a time.
class song_file : public file_readonly {
public:
    song_file(segno::bridge_service& s, uint64_t start) : m_segno(s), m_start(start) { open(); }
    ~song_file() { close(); }

    t_size read(void* to, t_size bytes, abort_callback& abort) override {
        size_t done = 0;
        while (done < bytes) {
            if (m_at == m_filled && !fill(abort)) break;
            const size_t n = std::min(bytes - done, m_filled - m_at);
            memcpy(static_cast<uint8_t*>(to) + done, m_buffer.data() + m_at, n);
            m_at += n;
            m_position += n;
            done += n;
        }
        return done;
    }
    t_filesize get_size(abort_callback& abort) override {
        if (!m_size) {
            const int64_t size = network(abort, [&] { return m_segno.streams().stream_size(m_stream); });
            m_size = size < 0 ? filesize_invalid : static_cast<t_filesize>(size);
        }
        return *m_size;
    }
    t_filesize get_position(abort_callback&) override { return m_position; }
    void seek(t_filesize to, abort_callback& abort) override {
        const t_filesize size = get_size(abort);
        if (size != filesize_invalid && to > size) throw exception_io_seek_out_of_range();
        const t_filesize first = m_position - m_at;
        if (to >= first && to <= first + m_filled) {
            m_at = static_cast<size_t>(to - first);
        } else {
            if (!network(abort, [&] { return m_segno.streams().stream_seek(m_stream, to); })) broke();
            m_at = m_filled = 0;
        }
        m_position = to;
    }
    bool can_seek() override { return true; }
    bool get_content_type(pfc::string_base&) override { return false; }
    void reopen(abort_callback& abort) override { seek(0, abort); }
    bool is_remote() override { return false; } // The core reads ahead and mends broken connections itself.

private:
    void open() {
        m_stream = m_segno.open_song(m_start);
        if (!m_stream) throw exception_io_not_found();
    }
    void close() {
        if (m_stream) m_segno.streams().stream_close(std::exchange(m_stream, nullptr));
    }
    [[noreturn]] void broke() {
        m_segno.songs().ended_badly(m_start, segno::starts::fate::broke);
        throw exception_io_data("Segno's bytes of this song broke off");
    }
    bool fill(abort_callback& abort) {
        const int64_t n = network(abort, [&] { return m_segno.streams().stream_read(m_stream, m_buffer.data(), m_buffer.size()); });
        if (n < 0) broke();
        m_at = 0;
        m_filled = static_cast<size_t>(n);
        return n > 0;
    }
    template <class F>
    auto network(abort_callback& abort, F&& work) {
        abort.check();
        if (!m_stream) { // the last one was cancelled, as foobar2000 does for a seek
            open();
            const uint64_t from = m_position - m_at + m_filled;
            if (from && !m_segno.streams().stream_seek(m_stream, from)) broke();
        }
        m_segno.songs().reads(m_start, true);
        const auto result = until_aborted(abort, [this] { m_segno.streams().stream_cancel(m_stream); }, work);
        m_segno.songs().reads(m_start, false);
        if (abort.is_aborting()) {
            close();
            throw exception_aborted();
        }
        return result;
    }

    segno::bridge_service& m_segno;
    const uint64_t m_start;
    segno_stream* m_stream = nullptr;
    std::vector<uint8_t> m_buffer = std::vector<uint8_t>(64 * 1024); // decoders read a few bytes at a time
    size_t m_at = 0, m_filled = 0;
    t_filesize m_position = 0;
    std::optional<t_filesize> m_size;
};

class songs : public filesystem {
public:
    bool get_canonical_path(const char* path, pfc::string_base& out) override {
        if (!is_our_path(path)) return false;
        out = path;
        return true;
    }
    bool is_our_path(const char* path) override { return read_song_path(path).start != 0; }
    bool get_display_path(const char* path, pfc::string_base& out) override { return get_canonical_path(path, out); }
    void open(file::ptr& out, const char* path, t_open_mode mode, abort_callback&) override {
        if ((mode & open_mode_mask) != open_mode_read) throw exception_io_denied_readonly();
        auto* const s = the_service_if_made();
        const auto song = read_song_path(path);
        if (!s || !song.start) throw exception_io_not_found();
        out = new service_impl_t<song_file>(*s, song.start);
    }
    void remove(const char*, abort_callback&) override { throw exception_io_denied_readonly(); }
    void move(const char*, const char*, abort_callback&) override { throw exception_io_denied_readonly(); }
    bool is_remote(const char*) override { return true; } // foobar2000 leaves it alone until it is played
    void get_stats(const char*, t_filestats& stats, bool& writeable, abort_callback&) override {
        stats = filestats_invalid;
        writeable = false;
    }
    void create_directory(const char*, abort_callback&) override { throw exception_io_denied_readonly(); }
    void list_directory(const char*, directory_callback&, abort_callback&) override { throw exception_io_not_found(); }
    bool supports_content_types() override { return false; }
};
FB2K_SERVICE_FACTORY(songs);

constexpr double fade_seconds = 0.15; // REQ-SND-08

// Gives samples only while Segno lets this start sound, with Segno's gain in them (REQ-SND-03). An input of our own because foobar2000's
// other places for a gain are the file's tags, which its settings can ignore.
class song_input final : public input_stubs {
public:
    void open(file::ptr, const char* path, t_input_open_reason reason, abort_callback& abort) {
        if (reason == input_open_info_write) throw exception_tagging_unsupported();
        m_segno = the_service_if_made();
        m_song = read_song_path(path);
        if (!m_segno) throw exception_io_not_found();
        const auto facts = m_segno->songs().find(m_song.start);
        if (!facts) throw exception_io_not_found("This song belongs to a live queue that is over");
        m_facts = *facts;
        if (reason == input_open_decode) open_decoder(abort);
    }

    void get_info(file_info& info, abort_callback& abort) {
        if (m_decoder.is_valid()) m_decoder->get_info(0, info, abort);
        info.set_replaygain(replaygain_info_invalid); // the gain is in the samples
        if (!m_facts.song) return;
        const auto& s = *m_facts.song;
        info.meta_set("title", segno::utf8(s.title).c_str());
        info.meta_set("artist", segno::utf8(s.artist_name).c_str());
        info.meta_set("album", segno::utf8(s.album_name).c_str());
        info.meta_set("album artist", segno::utf8(s.album_artist).c_str());
        if (m_decoder.is_empty()) info.set_length(static_cast<double>(s.duration) / 1000);
    }
    t_filestats2 get_stats2(uint32_t, abort_callback&) { return filestats2_invalid; }
    void retag(const file_info&, abort_callback&) { throw exception_tagging_unsupported(); }
    void remove_tags(abort_callback&) { throw exception_tagging_unsupported(); }

    void decode_initialize(unsigned flags, abort_callback& abort) {
        m_plays = (flags & input_flag_playback) != 0;
        m_over = m_plays && m_segno->songs().has_finished(m_song.start);
        m_from = true;
        if (m_plays && !m_segno->songs().allowed(m_song.start))
            fb2k::inMainThread([s = m_segno, start = m_song.start] { s->player().refused(start); });
        guarded(abort, [&] { m_decoder->initialize(0, flags, abort); });
    }
    bool decode_run(audio_chunk& chunk, abort_callback& abort) {
        auto& starts = m_segno->songs();
        if (m_plays) {
            const bool may = until_aborted(abort, [&] { starts.wake(); },
                                           [&] { return starts.wait(m_song.start, [&] { return abort.is_aborting(); }); });
            abort.check();
            if (!may) return false; // Segno wants another song by now
        }
        if (!guarded(abort, [&] { return m_decoder->run(chunk, abort); })) {
            if (m_plays) starts.finished(m_song.start, true);
            return false;
        }
        // foobar2000's own Repeat opens a song again that is over: nothing of it may be heard, and the player sees to the rest. It also
        // does so for a seek near the end, and then reads a little before it seeks.
        chunk.scale(static_cast<audio_sample>(m_over ? 0 : std::pow(10.0, m_facts.gain_db / 20) / (m_plays ? preamp() : 1)));
        if (m_plays && !m_over) {
            if (std::exchange(m_from, false)) m_faded = starts.fades_in(m_song.start) ? 0 : fade_seconds;
            fade(chunk);
            starts.gave_sound(m_song.start);
        }
        return true;
    }
    void decode_seek(double seconds, abort_callback& abort) {
        guarded(abort, [&] { m_decoder->seek(seconds, abort); });
        m_from = true;
        m_over = false;
        if (m_plays) m_segno->songs().finished(m_song.start, false);
    }
    bool decode_can_seek() { return m_decoder->can_seek(); }
    bool decode_get_dynamic_info(file_info& out, double& delta) { return m_decoder->get_dynamic_info(out, delta); }

    static bool g_is_our_content_type(const char*) { return false; }
    static bool g_is_our_path(const char* path, const char*) {
        const auto song = read_song_path(path);
        return song.start && !song.is_file;
    }
    static const char* g_get_name() { return "Segno"; }
    static GUID g_get_guid() {
        static constexpr GUID guid = {0x5c1f7a0e, 0x3d29, 0x4b6a, {0x9e, 0x52, 0x1d, 0x84, 0xc7, 0x3b, 0x60, 0xfa}};
        return guid;
    }

private:
    void open_decoder(abort_callback& abort) {
        const std::string whole = to_song_path(m_song.start, m_song.song_id);
        guarded(abort, [&] {
            file::ptr bytes;
            filesystem::g_open_read(bytes, whole.c_str(), abort);
            std::byte first[segno::enough_to_tell];
            size_t count = 0;
            if (m_facts.suffix.empty()) {
                count = bytes->read(first, sizeof first, abort);
                bytes->seek(0, abort);
            }
            const std::string path = whole + "." + segno::file_type(m_facts, std::span(first, count));
            input_entry::g_open_for_decoding(m_decoder, bytes, path.c_str(), abort);
        });
    }
    // What a decoder cannot go on with is a damaged file, unless its bytes had broken off before (REQ-SND-07).
    template <class F>
    auto guarded(abort_callback& abort, F&& work) {
        try {
            return work();
        } catch (const exception_aborted&) {
            throw;
        } catch (const std::exception&) {
            if (!abort.is_aborting()) m_segno->songs().ended_badly(m_song.start, segno::starts::fate::damaged);
            throw;
        }
    }
    // What foobar2000 will do to a song without ReplayGain info. Its preamp for those is for the user's own files, and Segno's gain is
    // complete without it (REQ-SND-03).
    static double preamp() { return replaygain_manager::get()->get_core_settings().query_scale(replaygain_info_invalid); }
    void fade(audio_chunk& chunk) {
        if (m_faded >= fade_seconds) return;
        const size_t channels = chunk.get_channel_count(), count = chunk.get_sample_count();
        audio_sample* sample = chunk.get_data();
        for (size_t i = 0; i < count; ++i) {
            const double loud = std::min(m_faded / fade_seconds + static_cast<double>(i) / (chunk.get_sample_rate() * fade_seconds), 1.0);
            for (size_t c = 0; c < channels; ++c) *sample++ *= static_cast<audio_sample>(loud);
        }
        m_faded += chunk.get_duration();
    }

    segno::bridge_service* m_segno = nullptr;
    song_path m_song;
    segno::starts::facts m_facts;
    input_decoder::ptr m_decoder;
    bool m_plays = false; // for the user to hear, not for a converter or a scan
    bool m_over = false;  // it was decoded to its end before, and nobody has sought in it since
    bool m_from = false;  // the next samples follow a start or a seek
    double m_faded = fade_seconds;
};
input_singletrack_factory_t<song_input> g_song_input;

} // namespace

song_path read_song_path(const char* path) {
    std::string_view rest(path);
    if (!rest.starts_with(scheme)) return {};
    rest.remove_prefix(scheme.size());
    song_path out;
    const auto [end, error] = std::from_chars(rest.data(), rest.data() + rest.size(), out.start);
    if (error != std::errc() || end == rest.data() + rest.size() || *end != '/') return {};
    rest.remove_prefix(static_cast<size_t>(end - rest.data()) + 1);
    const size_t dot = rest.rfind('.');
    out.is_file = dot != rest.npos;
    out.song_id = rest.substr(0, dot);
    return out;
}

std::string to_song_path(uint64_t start, const std::string& song_id) { return std::string(scheme) + std::to_string(start) + "/" + song_id; }
