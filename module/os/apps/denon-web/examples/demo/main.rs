//! The page with a speaker that isn't there: `cargo run -p denon-web --example demo`, http://localhost:8501.
//! It behaves enough like one to work on the page; the password is `denon`.

use denon_web::{auth, speaker};
mod fake;

fn main() {
    let l = std::net::TcpListener::bind("127.0.0.1:8501").expect("port 8501");
    println!("http://localhost:8501");
    let speaker = std::sync::Arc::new(fake::Fake::new());
    let s = speaker.clone();
    std::thread::spawn(move || {
        loop {
            let seen = s.status();
            s.radio.wait(seen, std::time::Duration::from_secs(20));
        }
    });
    denon_web::serve(l, speaker);
}
