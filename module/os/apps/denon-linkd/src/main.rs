fn main() {
    #[cfg(target_os = "linux")]
    denon_linkd::main();
    #[cfg(not(target_os = "linux"))]
    eprintln!("denon-linkd runs on the module only; `cargo test -p denon-linkd` tests its logic here");
}
