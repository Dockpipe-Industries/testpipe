use std::env;
use std::path::PathBuf;

fn main() {
    println!("cargo:rerun-if-env-changed=TESTPIPE_LIB_DIR");
    if let Some(path) = env::var_os("TESTPIPE_LIB_DIR") {
        let directory = PathBuf::from(path);
        if !directory.is_absolute() || !directory.is_dir() {
            panic!("TESTPIPE_LIB_DIR must be an absolute path to the SDK library directory");
        }
        println!("cargo:rustc-link-search=native={}", directory.display());
    }
    println!("cargo:rustc-link-lib=dylib=testpipe_sdk");
}
