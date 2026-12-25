//! Segno Core behind the C interface of `include/segno_bridge.h`, with foobar2000 as the player. The header says how it
//! is used. A bare "§" is a section of Segno's API, "REQ" a requirement of the Segno desktop apps, "FB" one of this
//! component.
//!
//! Structures cross as JSON, songs and covers as bytes. There are no rules about Segno here: those are the core's.

mod data;
mod host;
mod log;
mod presses;
mod requests;
mod session;
#[cfg(test)]
mod tests;
mod zone;

use std::{
    path::PathBuf,
    sync::{
        Arc, Mutex,
        atomic::{AtomicU64, Ordering},
    },
    time::{Duration, Instant},
};

use segno_client::{
    device::{Device, DeviceKind},
    player::Stream,
};
use serde::Deserialize;

use host::{Callbacks, lock};
use requests::Requests;
use session::{Session, Sessions, SignIn};

/// This computer, as the component knows it (REQ-SES-05).
#[derive(Deserialize)]
#[serde(rename_all = "camelCase", deny_unknown_fields)]
struct Config {
    install_id: String,
    name: String,
    model: Option<String>,
    #[serde(default)]
    laptop: bool,
    version: String,
    folder: PathBuf,
}

pub struct Bridge {
    device: Device,
    folder: PathBuf,
    callbacks: Callbacks,
    requests: Arc<Requests>,
    sessions: Arc<Mutex<Sessions>>,
    /// How many were started so far.
    count: AtomicU64,
}

impl Bridge {
    fn open(config: Config, callbacks: Callbacks) -> std::io::Result<Self> {
        log::start(&config.folder);
        let device = Device {
            install_id: config.install_id,
            name: config.name,
            platform: "windows".into(),
            model: config.model,
            app: "foobar2000-segno".into(),
            app_name: "Segno for foobar2000".into(),
            app_version: config.version,
            kind: if config.laptop { DeviceKind::Laptop } else { DeviceKind::Desktop },
            player: true,
        };
        let requests = Requests::new(callbacks)?;
        let (sessions, count) = (Arc::default(), AtomicU64::new(0));
        Ok(Self { device, folder: config.folder, callbacks, requests, sessions, count })
    }

    fn start(&self, sign_in: SignIn, plays: bool) -> bool {
        // Held until it runs, so that `close` finds it or it finds the end.
        let mut sessions = lock(&self.sessions);
        if sessions.current.is_some() || self.requests.has_ended() {
            return false;
        }
        let number = self.count.fetch_add(1, Ordering::SeqCst);
        let started = Session::start(sign_in, &self.device, &self.folder, self.callbacks, number, plays);
        let started = started.inspect_err(|error| tracing::error!(%error, "the core"));
        started.map(|session| sessions.add(Arc::new(session))).is_ok()
    }

    fn session(&self) -> Option<Arc<Session>> {
        lock(&self.sessions).current.clone()
    }

    /// FB-Q-03. Whether no callback is inside any more, also none of a session that ended before.
    fn close(&self, longest: Duration) -> bool {
        let until = Instant::now() + longest;
        self.requests.end();
        // They stay in the list: the next call has to wait for them again.
        let sessions = {
            let mut sessions = lock(&self.sessions);
            sessions.current = None;
            sessions.all.clone()
        };
        // The newest first: it may play, and an older one whose callback hangs takes all the time there is.
        let are_quiet =
            sessions.iter().rev().fold(true, |are_quiet, session| session.stop(until) & are_quiet);
        self.requests.wait(until) & are_quiet
    }
}

pub struct SongStream {
    stream: Mutex<Box<dyn Stream>>,
    cancel: Arc<dyn Fn() + Send + Sync>,
}

/// The C functions. Each `# Safety` is in the header: valid pointers, texts that end with a null.
#[allow(unsafe_code, clippy::missing_safety_doc)]
mod border {
    use std::{
        ffi::{CStr, c_char},
        panic::{AssertUnwindSafe, catch_unwind},
        ptr, slice,
    };

    use serde::de::DeserializeOwned;

    use super::*;
    use crate::{host::Given, presses::Press, requests::Request};

    /// Runs `work`, and gives `otherwise` when it panics: a panic must not go through C++.
    fn guarded<T>(otherwise: T, work: impl FnOnce() -> T) -> T {
        catch_unwind(AssertUnwindSafe(work)).unwrap_or(otherwise)
    }

    unsafe fn parse<T: DeserializeOwned>(json: *const c_char) -> Option<T> {
        if json.is_null() {
            return None;
        }
        // SAFETY: a text that ends with a null, as the header asks for.
        let json = unsafe { CStr::from_ptr(json) };
        // Only the place of the mistake: serde's own text can quote a password.
        let wrong = |error: &serde_json::Error| {
            tracing::error!(line = error.line(), column = error.column(), "JSON that is not in the header");
        };
        serde_json::from_slice(json.to_bytes()).inspect_err(wrong).ok()
    }

    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn segno_open(config: *const c_char, callbacks: *const Given) -> *mut Bridge {
        guarded(ptr::null_mut(), || {
            // SAFETY: as the header asks for.
            let (config, callbacks) = unsafe { (parse(config), callbacks.as_ref()) };
            let callbacks = callbacks.and_then(Given::all);
            let (Some(config), Some(callbacks)) = (config, callbacks) else { return ptr::null_mut() };
            let bridge = Bridge::open(config, callbacks);
            bridge.map_or(ptr::null_mut(), |bridge| Box::into_raw(Box::new(bridge)))
        })
    }

    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn segno_close(bridge: *const Bridge, longest_ms: u32) -> bool {
        // SAFETY: as the header asks for.
        let Some(bridge) = (unsafe { bridge.as_ref() }) else { return true };
        guarded(false, || bridge.close(Duration::from_millis(longest_ms.into())))
    }

    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn segno_start(bridge: *const Bridge, sign_in: *const c_char) -> bool {
        guarded(false, || {
            // SAFETY: as the header asks for.
            let (bridge, sign_in) = unsafe { (bridge.as_ref(), parse(sign_in)) };
            bridge.zip(sign_in).is_some_and(|(bridge, sign_in)| bridge.start(sign_in, true))
        })
    }

    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn segno_request(
        bridge: *const Bridge,
        number: u64,
        request: *const c_char,
    ) -> bool {
        guarded(false, || {
            // SAFETY: as the header asks for.
            let (bridge, request) = unsafe { (bridge.as_ref(), parse::<Request>(request)) };
            bridge.zip(request).is_some_and(|(bridge, request)| {
                bridge.requests.add(number, request, bridge.device.clone(), bridge.sessions.clone())
            })
        })
    }

    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn segno_cancel(bridge: *const Bridge, number: u64) -> bool {
        // SAFETY: as the header asks for.
        let bridge = unsafe { bridge.as_ref() };
        guarded(false, || bridge.is_some_and(|bridge| bridge.requests.cancel(number)))
    }

    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn segno_press(bridge: *const Bridge, press: *const c_char) -> bool {
        guarded(false, || {
            // SAFETY: as the header asks for.
            let (bridge, press) = unsafe { (bridge.as_ref(), parse::<Press>(press)) };
            let session = bridge.and_then(Bridge::session);
            session.zip(press).map(|(session, press)| press.tell(&session.client)).is_some()
        })
    }

    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn segno_player_event(
        bridge: *const Bridge,
        kind: i32,
        start: u64,
        value: u64,
    ) -> bool {
        // SAFETY: as the header asks for.
        let bridge = unsafe { bridge.as_ref() };
        guarded(false, || {
            bridge.and_then(Bridge::session).is_some_and(|session| session.player_event(kind, start, value))
        })
    }

    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn segno_stream_open(bridge: *const Bridge, start: u64) -> *mut SongStream {
        // SAFETY: as the header asks for.
        let bridge = unsafe { bridge.as_ref() };
        guarded(ptr::null_mut(), || {
            let song = bridge.and_then(Bridge::session).and_then(|session| session.song(start));
            song.map_or(ptr::null_mut(), |song| {
                let stream = song.open();
                let cancel = stream.canceller();
                Box::into_raw(Box::new(SongStream { stream: Mutex::new(stream), cancel }))
            })
        })
    }

    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn segno_stream_size(stream: *const SongStream) -> i64 {
        // SAFETY: as the header asks for.
        let Some(stream) = (unsafe { stream.as_ref() }) else { return -1 };
        guarded(-1, || lock(&stream.stream).size().and_then(|size| i64::try_from(size).ok()).unwrap_or(-1))
    }

    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn segno_stream_read(
        stream: *const SongStream,
        buffer: *mut u8,
        bytes: usize,
    ) -> i64 {
        // SAFETY: as the header asks for.
        let Some(stream) = (unsafe { stream.as_ref() }) else { return -1 };
        if bytes == 0 {
            return 0;
        }
        if buffer.is_null() {
            return -1;
        }
        // SAFETY: the component gives a buffer of `bytes` bytes that nothing else uses during the call.
        let buffer = unsafe { slice::from_raw_parts_mut(buffer, bytes) };
        guarded(-1, || {
            lock(&stream.stream).read(buffer).ok().and_then(|count| i64::try_from(count).ok()).unwrap_or(-1)
        })
    }

    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn segno_stream_seek(stream: *const SongStream, to: u64) -> bool {
        // SAFETY: as the header asks for.
        let Some(stream) = (unsafe { stream.as_ref() }) else { return false };
        guarded(false, || lock(&stream.stream).seek(to).is_ok())
    }

    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn segno_stream_cancel(stream: *const SongStream) {
        // SAFETY: as the header asks for.
        if let Some(stream) = unsafe { stream.as_ref() } {
            guarded((), || (stream.cancel)());
        }
    }

    #[unsafe(no_mangle)]
    pub unsafe extern "C" fn segno_stream_close(stream: *mut SongStream) {
        if !stream.is_null() {
            // SAFETY: it came from `segno_stream_open`, and the component uses it no more.
            guarded((), || drop(unsafe { Box::from_raw(stream) }));
        }
    }
}
