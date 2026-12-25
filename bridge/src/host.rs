//! The component's callbacks, and when they end.

use std::{
    ffi::{CString, c_char, c_void},
    ptr,
    sync::{Condvar, Mutex, MutexGuard, PoisonError},
    time::Instant,
};

pub type JsonCallback = extern "C" fn(context: *mut c_void, json: *const c_char);
pub type AnswerCallback = extern "C" fn(
    context: *mut c_void,
    number: u64,
    status: i32,
    json: *const c_char,
    bytes: *const u8,
    count: usize,
);

/// `segno_callbacks` of the header, where each function can be null.
#[repr(C)]
pub struct Given {
    pub context: *mut c_void,
    pub update: Option<JsonCallback>,
    pub player: Option<JsonCallback>,
    pub answer: Option<AnswerCallback>,
}

impl Given {
    pub fn all(&self) -> Option<Callbacks> {
        let Self { context, update, player, answer } = *self;
        Some(Callbacks { context, update: update?, player: player?, answer: answer? })
    }
}

#[derive(Clone, Copy)]
pub struct Callbacks {
    pub context: *mut c_void,
    pub update: JsonCallback,
    pub player: JsonCallback,
    pub answer: AnswerCallback,
}

// SAFETY: the component keeps `context` valid for every thread until `segno_close` has returned true, as the header
// says.
#[allow(unsafe_code)]
unsafe impl Send for Callbacks {}
// SAFETY: as above.
#[allow(unsafe_code)]
unsafe impl Sync for Callbacks {}

impl Callbacks {
    pub fn json(&self, callback: JsonCallback, json: &str) {
        // JSON writes a null character as an escape, so there is none in it.
        if let Ok(json) = CString::new(json) {
            callback(self.context, json.as_ptr());
        }
    }

    pub fn answer(&self, number: u64, status: i32, json: Option<&str>, bytes: Option<&[u8]>) {
        let json = json.and_then(|json| CString::new(json).ok());
        let json = json.as_ref().map_or(ptr::null(), |json| json.as_ptr());
        let (start, count) = bytes.map_or((ptr::null(), 0), |bytes| (bytes.as_ptr(), bytes.len()));
        (self.answer)(self.context, number, status, json, start, count);
    }
}

pub fn lock<T>(mutex: &Mutex<T>) -> MutexGuard<'_, T> {
    mutex.lock().unwrap_or_else(PoisonError::into_inner)
}

/// What callbacks go through. Once it is shut none begins any more, and `wait` says when the last one is over.
#[derive(Default)]
pub struct Gate {
    state: Mutex<State>,
    over: Condvar,
}

#[derive(Default)]
struct State {
    is_shut: bool,
    inside: usize,
}

impl Gate {
    pub fn through(&self, call: impl FnOnce()) {
        {
            let mut state = lock(&self.state);
            if state.is_shut {
                return;
            }
            state.inside += 1;
        }
        // It ends in a callback, which cannot unwind.
        call();
        lock(&self.state).inside -= 1;
        self.over.notify_all();
    }

    pub fn shut(&self) {
        lock(&self.state).is_shut = true;
    }

    /// Whether no callback is inside, at the latest at `until`.
    pub fn wait(&self, until: Instant) -> bool {
        let longest = until.saturating_duration_since(Instant::now());
        let state = lock(&self.state);
        let waited = self.over.wait_timeout_while(state, longest, |state| state.inside > 0);
        waited.unwrap_or_else(PoisonError::into_inner).0.inside == 0
    }
}
