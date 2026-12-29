//! The speaker's password (Denon DSD-501): SSH's and its page's (apps/denon-web, `auth`). Kept as the system's own hash;
//! no file: the one it is delivered with.

/// The hash, a line.
pub const FILE: &str = "/data/zd1/password";
/// The page's own: what it asks the password for, who is logged in.
pub const WEB: &str = "/data/zd1/web";
/// `denon`. Known to everybody: the page asks for another one.
pub const DELIVERED: &str = "$5$CocoonDSD501$3.WTT6Ryf9WkE806K0AU5Dsqxrn7EmWZE9i4zX23xo5";
/// /etc/shadow points here.
const SHADOW: &str = "/run/shadow";

pub fn hash() -> String {
    let kept = std::fs::read_to_string(FILE).unwrap_or_default();
    // never a line that lets everybody in
    if kept.trim().starts_with("$5$") { kept.trim().into() } else { DELIVERED.into() }
}

/// None: the delivered one again.
pub fn set(hash: Option<&str>) -> Result<(), String> {
    match hash {
        Some(h) => super::write_private(FILE, &format!("{h}\n"))?,
        None => super::remove(FILE.as_ref())?,
    }
    publish()
}

/// For SSH: at the start, and after a change.
pub fn publish() -> Result<(), String> {
    super::write_private(SHADOW, &format!("root:{}:1::::::\n", hash()))
}
