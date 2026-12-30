use std::fs;
use std::path::{Path, PathBuf};

fn main() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let out = PathBuf::from(std::env::var("OUT_DIR").unwrap());
    let dep = |name: &str| PathBuf::from(std::env::var(name).unwrap_or_else(|_| panic!("{name} is not set by a dependency")));

    // The web API of the crates below: each group's include root (margen/<group>.h for C, glue/<group>.h for C++), and
    // margen-abi's conventions.
    let abi = dep("DEP_MARGEN_ABI_INCLUDE");
    let webapi = [dep("DEP_MARGEN_CSSSTYLE_WEBAPI"), dep("DEP_MARGEN_MARKDOM_WEBAPI"), dep("DEP_MARGEN_DOMTREE_WEBAPI"), dep("DEP_MARGEN_BOXLAYOUT_WEBAPI"), dep("DEP_MARGEN_ANIMTIMELINE_WEBAPI"), dep("DEP_MARGEN_SVGDOM_WEBAPI")];

    // The Window (include/margen/window.h, defined in shim/window.cpp), on WebKit's flags and the native roots of the
    // crates it builds documents with.
    // The init struct borrows its strings, so its Rust type carries their lifetime, which bindgen cannot write.
    let ffi = margen_build::Ffi::new("window")
        .header("window_layout.h")
        .header("window_loading.h")
        .callback_structs(&["margen_window_layout", "margen_window_loading_functions"])
        .dep("margen_abi", "margen_abi::sys")
        .dep("margen_cssstyle", "cssstyle::sys")
        .dep("margen_domtree", "domtree::sys")
        .dep("margen_animtimeline", "animtimeline::sys")
        .replace("margen_window_init", WINDOW_INIT);
    let mut build = cc::Build::new();
    margen_build::Native::new()
        .dep("margen_loader")
        .dep("margen_imgcodec")
        .dep("margen_cssstyle")
        .dep("margen_svgdom")
        .dep("margen_markdom")
        .dep("margen_domtree")
        .dep("margen_wtf")
        .configure(&mut build);
    ffi.configure(&mut build);
    for dir in &webapi {
        build.include(dir);
    }
    let loader = dep("DEP_MARGEN_LOADER_INCLUDE");
    build.include(manifest.join("include")).include(&abi).include(&loader).include(dep("DEP_MARGEN_LOADER_SHIM"));
    build.define("BUILDING_WebCore", None);
    build.define("STATICALLY_LINKED_WITH_PAL", None);
    build.define("STATICALLY_LINKED_WITH_WTF", None);
    for file in ["window.cpp", "window_loading.cpp", "window_images.cpp"] {
        build.file(manifest.join("shim").join(file));
    }
    build.compile("margen_window");
    ffi.generate();

    // libmargen exports the C API and nothing else. The C functions live in the static libraries of the crates below,
    // which a linker only takes from when something asks for a symbol, so the linker is told the name of every public
    // function (export_c_api, below).
    let mut headers = vec![abi.join("margen/abi.h"), manifest.join("include/margen/margen.h"), manifest.join("include/margen/window.h")];
    headers.push(loader.join("margen/loader.h"));
    headers.push(webapi[2].join("margen/common.h"));
    headers.push(webapi[2].join("margen/dom.h"));
    headers.push(webapi[1].join("margen/html.h"));
    headers.push(webapi[5].join("margen/svg.h"));
    headers.push(webapi[0].join("margen/cssom.h"));
    headers.push(webapi[3].join("margen/cssom_view.h"));
    headers.push(webapi[4].join("margen/web_animations.h"));
    let mut names: Vec<String> = headers.iter().flat_map(|h| exported_functions(h)).collect();
    names.sort();
    names.dedup();
    let list = names.join("\n") + "\n";
    fs::write(out.join("exports.txt"), &list).unwrap();
    export_c_api(&names, &out);
    // The tests compare the library's exports with this list.
    println!("cargo:rustc-env=MARGEN_EXPORTS={}", out.join("exports.txt").display());

    println!("cargo:rerun-if-changed=build.rs");
    println!("cargo:rerun-if-changed=shim");
    println!("cargo:rerun-if-changed=include");
    for header in &headers {
        println!("cargo:rerun-if-changed={}", header.display());
    }
}

/// Tells the linker to take every function of the C API into the shared library and to export those only. Each system's
/// linker has its own options for it; the names go in files, because there are too many for a command line.
fn export_c_api(names: &[String], out: &Path) {
    let lines = |line: &dyn Fn(&str) -> String| names.iter().map(|name| line(name)).collect::<String>();
    let write = |file: &str, text: String| {
        let path = out.join(file);
        fs::write(&path, text).unwrap();
        // In a response file and on every linker's command line, a forward slash works on Windows too.
        path.display().to_string().replace('\\', "/")
    };
    let link_arg = |arg: String| println!("cargo:rustc-cdylib-link-arg=-Wl,{arg}");
    match std::env::var("CARGO_CFG_TARGET_OS").unwrap().as_str() {
        // C names have an underscore in front. A symbol that nothing defines is an error already.
        "macos" => {
            link_arg(format!("-exported_symbols_list,{}", write("exports.list", lines(&|name| format!("_{name}\n")))));
            link_arg(format!("@{}", write("undefined.rsp", lines(&|name| format!("-u\n_{name}\n")))));
            link_arg("-install_name,@rpath/libmargen.dylib".to_owned());
        }
        // An exported name is asked for as well.
        "windows" => link_arg(format!("@{}", write("exports.rsp", lines(&|name| format!("-Xlink=-export:{name}\n"))))),
        // Everything but the exported names stays local. -z defs makes a symbol that nothing defines an error when the
        // library is linked, not when it is loaded.
        _ => {
            let script = format!("{{\n  global:\n{}  local: *;\n}};\n", lines(&|name| format!("    {name};\n")));
            link_arg(format!("--version-script={}", write("exports.map", script)));
            link_arg(format!("@{}", write("undefined.rsp", lines(&|name| format!("--undefined={name}\n")))));
            // A sanitizer build (scripts/gha-build/security.sh) is the exception: it leaves the sanitizer runtime's symbols for
            // the program that loads a shared library to provide, so they are undefined here by design.
            let sanitized = std::env::var("CARGO_ENCODED_RUSTFLAGS").is_ok_and(|flags| flags.contains("-fsanitize="));
            if !sanitized {
                link_arg("-z,defs".to_owned());
            }
            link_arg("-soname,libmargen.so".to_owned());
        }
    }
}

/// `margen_window_init` (margen/window.h) in Rust, field for field.
const WINDOW_INIT: &str = "
#[repr(C)]
#[derive(Clone, Copy)]
pub struct margen_window_init<'a> {
    pub struct_size: usize,
    pub html: margen_abi::Str<'a>,
    pub content_type: margen_abi::Str<'a>,
    pub base_url: margen_abi::Str<'a>,
    pub width: u32,
    pub height: u32,
    pub device_pixel_ratio: f64,
    pub media_type: margen_abi::Str<'a>,
    pub color_scheme: margen_abi::Str<'a>,
    pub engines: *const margen_engine,
    pub engine_count: usize,
    pub load_hook: *mut margen_load_hook,
    pub load_cors: bool,
    pub load_csp: bool,
    pub load_limits: [u64; 7],
}
";

/// The names of the functions a public header declares with MARGEN_API (not its inline helpers).
fn exported_functions(header: &Path) -> Vec<String> {
    let text = fs::read_to_string(header).unwrap_or_else(|e| panic!("{}: {e}", header.display()));
    let mut names = Vec::new();
    for line in text.lines() {
        // common.h declares the array free functions of the number and boolean sequences with a macro.
        if let Some(args) = line.trim_start().strip_prefix("MARGEN_SEQUENCE(") {
            if let Some((name, _)) = args.split_once(',') {
                names.push(format!("margen_{}_array_free", name.trim()));
            }
            continue;
        }
        let Some(rest) = line.trim_start().strip_prefix("MARGEN_API ") else { continue };
        let Some(open) = rest.find('(') else { continue };
        let name: String = rest[..open].chars().rev().take_while(|c| c.is_ascii_alphanumeric() || *c == '_').collect::<String>().chars().rev().collect();
        if name.starts_with("margen_") {
            names.push(name);
        }
    }
    names
}
