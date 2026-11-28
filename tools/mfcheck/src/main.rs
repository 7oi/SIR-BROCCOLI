// Offline check of a firmware package with M-Flasher's own parsing and model
// analysis (formats.rs / boards.rs copied unmodified from m-flasher, MIT).
#![allow(dead_code)]
mod boards;
mod formats;
use boards::{Analysis, CHIP_KEY, FLASH_SIZE};
use formats::{app_files_status, app_table, AppStatus, Package, BOOT_AREA, SECTOR};

fn main() {
    let a: Vec<String> = std::env::args().collect();
    let pkg = Package::parse(&std::fs::read(&a[1]).unwrap()).expect("package");
    let current = std::fs::read(&a[2]).unwrap();
    println!("identity: {}  model: {}", pkg.identity, pkg.model());
    let before = Analysis::new(&current, Some(0x856014), CHIP_KEY);
    let board = before.board.expect("board");
    println!("unit: {} (certain {}), bootloader {}, firmware {}", board.name, before.certain, before.bootloader_text, before.firmware_text);
    println!("package model accepted for this board: {}", board.models.contains(&pkg.model()));
    let mut padded = pkg.flash.clone();
    padded.resize(FLASH_SIZE, 0xFF);
    println!("decrypts with chip key: {:?}", app_files_status(&padded, CHIP_KEY) == AppStatus::Ok);
    // the install plan: [BOOT_AREA, package length) replaced
    let mut target = current.clone();
    target[BOOT_AREA..pkg.flash.len()].copy_from_slice(&pkg.flash[BOOT_AREA..]);
    let changed: Vec<usize> = (0..FLASH_SIZE / SECTOR).filter(|s| current[s * SECTOR..(s + 1) * SECTOR] != target[s * SECTOR..(s + 1) * SECTOR]).collect();
    println!("sectors written: {} (0x{:05X}..0x{:05X})", changed.len(), changed.first().unwrap() * SECTOR, (changed.last().unwrap() + 1) * SECTOR);
    for &(lo, hi) in board.factory {
        println!("factory 0x{lo:05X}-0x{hi:05X} untouched: {}", current[lo..hi] == target[lo..hi]);
    }
    println!("boot area untouched: {}", current[..BOOT_AREA] == target[..BOOT_AREA]);
    let after = Analysis::new(&target, Some(0x856014), CHIP_KEY);
    println!("after install: board {:?}, firmware '{}', app {:?}", after.board.map(|b| b.name), after.firmware_text, app_files_status(&target, CHIP_KEY));
    for e in app_table(&target, CHIP_KEY) { println!("  {:14} addr=0x{:06X} len=0x{:06X} attr=0x{:02X}", e.name, e.addr, e.len, e.attr); }
}
