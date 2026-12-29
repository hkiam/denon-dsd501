fn main() {
    const FFMPEG: [&str; 9] = [
        "mpegaudiodec_common",
        "mpegaudiodecheader",
        "mpegaudio",
        "mpegaudiodata",
        "mpegaudiotabs",
        "mpegaudiodsp_data",
        "mpegaudiodsp_fixed",
        "dct32_fixed",
        "vlc",
    ];
    let mut cc = cc::Build::new();
    // ARM code: the decoder's assembly (32 x 32 -> 64 bit multiplications) has no Thumb form on this core
    if std::env::var("CARGO_CFG_TARGET_ARCH").as_deref() == Ok("arm") {
        cc.flag("-marm");
    }
    cc.std("gnu17")
        .file("../mp3dec.c")
        .files(FFMPEG.map(|f| format!("../ffmpeg/{f}.c")))
        .flag("-include")
        .flag("../av.h")
        .include("..")
        .include("../ffmpeg")
        .warnings(false)
        .flag("-w")
        .compile("zd1mp3");
    for f in ["../mp3dec.c", "../mp3dec.h", "../av.h", "../ffmpeg"] {
        println!("cargo:rerun-if-changed={f}");
    }
}
