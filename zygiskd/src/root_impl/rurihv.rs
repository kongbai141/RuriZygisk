// src/root_impl/rurihv.rs

//! RuriHV NS-EL2 Hypervisor Framework integration for RuriZygisk.

use std::fs;
use std::path::Path;

const RURIHV_PRCTL_OPTION: libc::c_int = 0x52555249;
const RURIHV_PR_CORE_INFO: libc::c_ulong = 2;

pub const RURIHV_MANAGER_DE_MODULES_DIR: &str = "/data/user_de/0/io.rurihv.manager/files/modules";
pub const RURIHV_MANAGER_MODULES_DIR: &str = "/data/user/0/io.rurihv.manager/files/modules";
pub const RURIHV_ADB_MODULES_DIR: &str = "/data/adb/rurihv/modules";

#[repr(C)]
#[derive(Default)]
struct RuriHvCoreInfo {
    abi_version: u32,
    active_modules: u32,
    donated_pages: u32,
    s2_pool_used: u32,
    s2_pool_total: u32,
    watch_active: u32,
    watch_cold_uid: u32,
    scope_uid_count: u32,
    watch_pgd_pa: u64,
    dropped_events: u64,
    reserved: [u64; 2],
}

pub enum Version {
    Supported,
}

pub fn detect_version() -> Option<Version> {
    let mut info = RuriHvCoreInfo::default();
    let rc = unsafe {
        libc::prctl(
            RURIHV_PRCTL_OPTION,
            RURIHV_PR_CORE_INFO,
            &mut info as *mut RuriHvCoreInfo as libc::c_ulong,
            0 as libc::c_ulong,
            0 as libc::c_ulong,
        )
    };
    if rc == 0 && info.abi_version >= 1 {
        return Some(Version::Supported);
    }
    if Path::new(RURIHV_MANAGER_DE_MODULES_DIR).exists()
        || Path::new(RURIHV_MANAGER_MODULES_DIR).exists()
        || Path::new(RURIHV_ADB_MODULES_DIR).exists()
    {
        return Some(Version::Supported);
    }
    None
}

pub fn uid_is_manager(uid: i32) -> bool {
    if uid < 10000 {
        return false;
    }
    for dir in ["/data/user_de/0/io.rurihv.manager", "/data/user/0/io.rurihv.manager"] {
        if let Ok(meta) = fs::metadata(dir) {
            use std::os::unix::fs::MetadataExt;
            if meta.uid() as i32 == uid {
                return true;
            }
        }
    }
    false
}

pub fn uid_granted_root(_uid: i32) -> bool {
    false
}

pub fn uid_should_umount(_uid: i32) -> bool {
    false
}
