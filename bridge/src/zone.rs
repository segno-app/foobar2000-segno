//! The user's time zone, for the headings of dates (REQ-BRW-03).
#![allow(unsafe_code)]

#[cfg(not(windows))]
use segno_client::api::Time;

#[cfg(not(windows))]
/// Non-Windows test fallback (UTC) so the Rust bridge test suite can run on macOS/Linux.
pub fn offset(_time: Time) -> i32 {
    0
}

#[cfg(windows)]
mod win {
    use std::{mem, ptr};

    use segno_client::api::Time;
    use windows_sys::Win32::{
        Foundation::{FILETIME, SYSTEMTIME},
        System::Time::{
            DYNAMIC_TIME_ZONE_INFORMATION, FileTimeToSystemTime, SystemTimeToFileTime,
            SystemTimeToTzSpecificLocalTimeEx,
        },
    };

    /// Milliseconds from Windows' first day, in 1601, to 1970.
    const TO_1970_MS: u64 = 11_644_473_600_000;

    /// The seconds the local time is ahead of UTC at this moment, with the summer time of that year.
    pub fn offset(time: Time) -> i32 {
        offset_in(ptr::null(), time).unwrap_or(0)
    }

    /// `zone`: null for the one Windows uses, else it points to one.
    fn offset_in(zone: *const DYNAMIC_TIME_ZONE_INFORMATION, time: Time) -> Option<i32> {
        let ticks = time.0.checked_add(TO_1970_MS)?.checked_mul(10_000)?;
        let [low, high] = [ticks, ticks >> 32].map(|part| (part & 0xffff_ffff) as u32);
        let there = FILETIME { dwLowDateTime: low, dwHighDateTime: high };
        // SAFETY: plain numbers, for which zero is a value.
        let (mut utc, mut local): (SYSTEMTIME, SYSTEMTIME) = unsafe { mem::zeroed() };
        let mut here = FILETIME { dwLowDateTime: 0, dwHighDateTime: 0 };
        // SAFETY: every pointer is to a value of this function, or `zone`.
        let done = unsafe {
            FileTimeToSystemTime(&there, &mut utc) != 0
                && SystemTimeToTzSpecificLocalTimeEx(zone, &utc, &mut local) != 0
                && SystemTimeToFileTime(&local, &mut here) != 0
        };
        let here = u64::from(here.dwHighDateTime) << 32 | u64::from(here.dwLowDateTime);
        done.then(|| i32::try_from((here as i64 - ticks as i64) / 10_000_000).ok()).flatten()
    }

    #[cfg(test)]
    mod tests {
        use windows_sys::Win32::System::Time::EnumDynamicTimeZoneInformation;

        use super::*;

        /// 2026-01-15 and 2026-07-15, noon in UTC.
        const DAYS: [Time; 2] = [Time(1_768_478_400_000), Time(1_784_116_800_000)];

        #[test]
        fn a_zone_with_summer_time() {
            // SAFETY: plain numbers, for which zero is a value.
            let mut zone: DYNAMIC_TIME_ZONE_INFORMATION = unsafe { mem::zeroed() };
            let name: Vec<u16> = "AUS Eastern Standard Time\0".encode_utf16().collect();
            let mut index = 0;
            while !zone.TimeZoneKeyName.starts_with(&name) {
                // SAFETY: `zone` has room for one.
                assert_eq!(unsafe { EnumDynamicTimeZoneInformation(index, &mut zone) }, 0, "Windows has it");
                index += 1;
            }
            assert_eq!(DAYS.map(|day| offset_in(&zone, day)), [Some(39_600), Some(36_000)]);
        }

        #[test]
        fn the_zone_of_this_computer() {
            assert!(
                DAYS.iter().all(|day| offset_in(ptr::null(), *day).is_some_and(|offset| offset % 900 == 0))
            );
        }
    }
}

#[cfg(windows)]
pub use win::offset;
