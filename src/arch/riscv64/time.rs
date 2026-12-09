// Copyright (c) 2025 Syswonder
// hvisor is licensed under Mulan PSL v2.
// You can use this software according to the terms and conditions of the Mulan PSL v2.
// You may obtain a copy of Mulan PSL v2 at:
//     http://license.coscl.org.cn/MulanPSL2
// THIS SOFTWARE IS PROVIDED ON AN "AS IS" BASIS, WITHOUT WARRANTIES OF ANY KIND, EITHER
// EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO NON-INFRINGEMENT, MERCHANTABILITY OR
// FIT FOR A PARTICULAR PURPOSE.
// See the Mulan PSL v2 for more details.
//
// Syswonder Website:
//      https://www.syswonder.org
//
// Authors: Jingyu Liu <liujingyu24s@ict.ac.cn>
//

use crate::platform::__board::TIMEBASE_FREQ;
use riscv::register::time;

static mut TIMEBASE: u64 = 0;

/// Note: You should call this function once during initialization.
#[allow(unused)]
pub fn init_timebase() {
    unsafe {
        TIMEBASE = time::read() as u64;
    }
}

#[allow(unused)]
pub fn get_timebase() -> u64 {
    unsafe { TIMEBASE }
}

#[allow(unused)]
pub fn get_timefreq() -> u64 {
    TIMEBASE_FREQ
}

#[allow(unused)]
pub fn read_time() -> u64 {
    // Now only support 64-bit system.
    time::read() as u64
}

fn elapsed_ticks() -> u64 {
    read_time().wrapping_sub(get_timebase())
}

fn ticks_to_time(ticks: u64, units_per_second: u64) -> u64 {
    (u128::from(ticks) * u128::from(units_per_second) / u128::from(TIMEBASE_FREQ)) as u64
}

/// Return time in nanoseconds since some arbitrary point in the past.
#[allow(unused)]
pub fn get_time_ns() -> u64 {
    ticks_to_time(elapsed_ticks(), 1_000_000_000)
}

/// Return time in microseconds since some arbitrary point in the past.
#[allow(unused)]
pub fn get_time_us() -> u64 {
    ticks_to_time(elapsed_ticks(), 1_000_000)
}

/// Return time in milliseconds since some arbitrary point in the past.
#[allow(unused)]
pub fn get_time_ms() -> u64 {
    ticks_to_time(elapsed_ticks(), 1_000)
}

/// Return time in seconds since some arbitrary point in the past.
#[allow(unused)]
pub fn get_time_s() -> u64 {
    elapsed_ticks() / TIMEBASE_FREQ
}

#[cfg(test)]
#[test_case]
fn test_long_uptime_conversion() {
    let seconds = 31_536_000;
    let ticks = seconds * TIMEBASE_FREQ + TIMEBASE_FREQ / 2;
    assert_eq!(ticks_to_time(ticks, 1_000_000_000), 31_536_000_500_000_000);
    assert_eq!(ticks_to_time(ticks, 1_000_000), 31_536_000_500_000);
}
