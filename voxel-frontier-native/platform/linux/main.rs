//! Linux-native process entry for the shared VoxelFrontier engine.
//! No shell, subprocess, UTF-8 lossy conversion, or alternate world storage.
use std::{
    env,
    ffi::{c_char, c_int, c_uint, OsString},
    os::unix::ffi::OsStringExt,
    process::ExitCode,
};

const CORE_ABI: c_uint = 1;
const VERSION: &str = "1.3";
const HELP: &str = "VoxelFrontier Native 1.3 — Linux / Rust\n  --world <существующий.vfs>\n  --new-world-menu\n  --coop-menu\n  --local-coop-menu\n  --list-import <старый.json>\n  --import-go <старый.json> <новый.vfs> <номер>\n  --version\n  --frontend-info\nБез аргументов открывает меню игры.";

extern "C" {
    fn vf_core_abi_version() -> c_uint;
    fn vf_app_run(argc: c_int, argv: *mut *mut c_char) -> c_int;
}

#[derive(Debug, PartialEq, Eq)]
enum Mode {
    Run,
    Help,
    Version,
    Info,
}

// Validate option names and arity; preserve every argument byte otherwise.
// The core remains the authority for opening/importing worlds and path safety.
fn classify(args: &[Vec<u8>]) -> Result<Mode, &'static str> {
    let (option, tail) = match args.split_first() {
        None => return Ok(Mode::Run),
        Some(pair) => pair,
    };
    let (mode, count) = match option.as_slice() {
        b"--help" => (Mode::Help, 0),
        b"--version" => (Mode::Version, 0),
        b"--frontend-info" => (Mode::Info, 0),
        b"--new-world-menu" | b"--coop-menu" | b"--local-coop-menu" => (Mode::Run, 0),
        b"--world" | b"--list-import" | b"--smoke" | b"--smoke-parity" => (Mode::Run, 1),
        b"--import-go" => (Mode::Run, 3),
        _ => return Err("Неизвестный параметр. Используй --help."),
    };
    if tail.len() != count {
        return Err("Неверное количество аргументов. Используй --help.");
    }
    if tail.iter().any(|a| a.is_empty()) {
        return Err("Пустой аргумент недопустим.");
    }
    if option == b"--import-go" && !tail[2].iter().all(u8::is_ascii_digit) {
        return Err("Номер персонажа должен быть неотрицательным целым числом.");
    }
    Ok(mode)
}

fn argument_bytes(args: impl IntoIterator<Item = OsString>) -> Vec<Vec<u8>> {
    args.into_iter().map(OsStringExt::into_vec).collect()
}

/// The core C ABI is synchronous: neither argv nor its pointers are retained.
/// Each string is backed by an owned mutable buffer, and argv ends with NULL.
/// This gives C the conventional argc/argv layout without a subprocess.
fn with_c_argv<R>(
    args: Vec<Vec<u8>>,
    call: impl FnOnce(c_int, *mut *mut c_char) -> R,
) -> Result<R, &'static str> {
    let count = c_int::try_from(args.len()).map_err(|_| "Слишком много аргументов.")?;
    if args.iter().any(|a| a.contains(&0)) {
        return Err("Аргумент содержит NUL.");
    }
    let mut storage: Vec<Vec<u8>> = args
        .into_iter()
        .map(|mut bytes| {
            bytes.push(0);
            bytes
        })
        .collect();
    let mut pointers: Vec<*mut c_char> = storage
        .iter_mut()
        .map(|bytes| bytes.as_mut_ptr().cast())
        .collect();
    pointers.push(std::ptr::null_mut());
    Ok(call(count, pointers.as_mut_ptr()))
}

fn run(args: Vec<Vec<u8>>) -> Result<c_int, &'static str> {
    let (program, tail) = args.split_first().ok_or("Отсутствует argv[0].")?;
    if program.is_empty() {
        return Err("Отсутствует имя программы.");
    }
    let mode = classify(tail)?;
    match mode {
        Mode::Help => { println!("{HELP}"); return Ok(0); }
        Mode::Version => { println!("VoxelFrontier Native {VERSION} (Linux Rust)"); return Ok(0); }
        Mode::Run | Mode::Info => {}
    }
    // SAFETY: this parameterless query belongs to the linked core.
    let abi = unsafe { vf_core_abi_version() };
    if abi != CORE_ABI {
        return Err("Несовместимая версия ABI ядра VoxelFrontier.");
    }
    if mode == Mode::Info {
        println!("frontend=rust; platform=linux; version={VERSION}; core_abi={abi}; target={}", env::consts::ARCH);
        return Ok(0);
    }
    with_c_argv(args, |argc, argv| {
        // SAFETY: the C ABI contract accepts mutable NUL-terminated strings,
        // a NULL pointer sentinel and synchronous ownership for this call.
        unsafe { vf_app_run(argc, argv) }
    })
}

fn main() -> ExitCode {
    match run(argument_bytes(env::args_os())) {
        Ok(status) => ExitCode::from(u8::try_from(status).unwrap_or(1)),
        Err(reason) => { eprintln!("VoxelFrontier: {reason}"); ExitCode::from(2) }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::ffi::CStr;
    fn bytes(args: &[&[u8]]) -> Vec<Vec<u8>> { args.iter().map(|a| a.to_vec()).collect() }
    #[test]
    fn existing_commands_keep_arity() {
        assert_eq!(classify(&[]), Ok(Mode::Run));
        for flag in [b"--new-world-menu".as_slice(), b"--coop-menu", b"--local-coop-menu"] {
            assert_eq!(classify(&bytes(&[flag])), Ok(Mode::Run));
            assert!(classify(&bytes(&[flag, b"extra"])).is_err());
        }
        for flag in [b"--world".as_slice(), b"--list-import", b"--smoke", b"--smoke-parity"] {
            assert_eq!(classify(&bytes(&[flag, b"path with spaces"])), Ok(Mode::Run));
            assert!(classify(&bytes(&[flag])).is_err());
            assert!(classify(&bytes(&[flag, b""])).is_err());
        }
        assert_eq!(classify(&bytes(&[b"--import-go", b"old.json", b"new.vfs", b"02"])), Ok(Mode::Run));
        assert!(classify(&bytes(&[b"--import-go", b"old.json", b"new.vfs", b"-1"])).is_err());
        assert!(classify(&bytes(&[b"--unknown"])).is_err());
        assert_eq!(classify(&bytes(&[b"--help"])), Ok(Mode::Help));
        assert_eq!(classify(&bytes(&[b"--version"])), Ok(Mode::Version));
        assert_eq!(classify(&bytes(&[b"--frontend-info"])), Ok(Mode::Info));
    }
    #[test]
    fn forwards_exact_bytes_and_null_sentinel() {
        let input = argument_bytes([
            OsString::from("./VoxelFrontier-Native"),
            OsString::from("--world"),
            OsString::from_vec(b"a space /\xff;$(literal).vfs".to_vec()),
        ]);
        let reference = input.clone();
        let result = with_c_argv(input, |argc, argv| unsafe {
            assert_eq!(argc, 3);
            assert!((*argv.add(argc as usize)).is_null());
            for i in 0..argc as usize {
                assert_eq!(CStr::from_ptr(*argv.add(i)).to_bytes(), reference[i]);
            }
            // Writable C buffers, not immutable CString::as_ptr pointers.
            *(*argv.add(2)) = b'b' as c_char;
            assert_eq!(CStr::from_ptr(*argv.add(2)).to_bytes()[0], b'b');
            37
        });
        assert_eq!(result, Ok(37));
    }
    #[test]
    fn nul_input_never_crosses_ffi() {
        assert!(with_c_argv(bytes(&[b"a\0b"]), |_, _| { panic!("must not call"); }).is_err());
    }
}
