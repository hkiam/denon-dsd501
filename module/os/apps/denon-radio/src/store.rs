//! The stations a person keeps, in their order, and which of them the source key's three places have.

use crate::net::tidy;
use serde_json::{Value, json};
use std::path::PathBuf;
use url::Url;

/// Enough for a person, and small enough for a file that is written whole.
const MOST: usize = 100;
pub const PLACES: u8 = 3;

#[derive(Clone, Debug, Default, PartialEq)]
pub struct Station {
    /// ours; 0: not kept
    pub id: u32,
    /// radio-browser.info's; empty: typed in
    pub uuid: String,
    pub name: String,
    pub url: String,
    /// where it is from, as shown
    pub about: String,
    /// its place on the source key, 1-3; 0: none
    pub preset: u8,
}

fn host(url: &str) -> Option<String> {
    let u = Url::parse(url).ok().filter(|u| matches!(u.scheme(), "http" | "https"))?;
    u.host_str().map(str::to_string)
}

impl Station {
    /// From outside (the page, our file): None if it can't be one.
    pub fn from_json(v: &Value) -> Option<Station> {
        let s = |k: &str| v[k].as_str().unwrap_or("").trim();
        let url = s("url");
        let host = host(url).filter(|_| url.len() <= 1000)?;
        let uuid = s("uuid");
        let good = uuid.len() == 36 && uuid.bytes().all(|b| b.is_ascii_hexdigit() || b == b'-');
        let name = tidy(s("name"), 100);
        Some(Station {
            id: v["id"].as_u64().and_then(|n| n.try_into().ok()).unwrap_or(0),
            uuid: if good { uuid.to_ascii_lowercase() } else { String::new() },
            name: if name.is_empty() { host } else { name },
            url: url.to_string(),
            about: tidy(s("about"), 60),
            preset: v["preset"].as_u64().filter(|p| *p <= PLACES.into()).unwrap_or(0) as u8,
        })
    }

    pub fn to_json(&self) -> Value {
        json!({ "id": self.id, "uuid": self.uuid, "name": self.name, "url": self.url, "about": self.about,
                "preset": self.preset })
    }

    /// Typed in without a name: its address stands for it.
    pub fn nameless(&self) -> bool {
        host(&self.url).as_ref() == Some(&self.name)
    }

    pub fn same(&self, o: &Station) -> bool {
        self.url == o.url || !self.uuid.is_empty() && self.uuid == o.uuid
    }
}

#[derive(Default)]
pub struct Store {
    path: Option<PathBuf>,
    pub list: Vec<Station>,
    /// another after each change
    pub changes: u64,
}

impl Store {
    /// None: only as long as we run.
    pub fn open(path: Option<PathBuf>) -> Store {
        let mut s = Store { path, ..Store::default() };
        let Some(p) = &s.path else { return s };
        let text = match std::fs::read(p) {
            Ok(t) => t,
            Err(e) => {
                if e.kind() != std::io::ErrorKind::NotFound {
                    tracing::warn!(%e, "the stations can't be read");
                }
                return s;
            }
        };
        match serde_json::from_slice::<Value>(&text).ok().as_ref().and_then(|v| v["stations"].as_array()) {
            Some(l) => {
                for v in l.iter().take(MOST) {
                    let Some(mut n) = Station::from_json(v) else { continue };
                    if n.id == 0 || s.get(n.id).is_some() {
                        n.id = s.free();
                    }
                    if s.preset(n.preset).is_some() {
                        n.preset = 0;
                    }
                    s.list.push(n);
                }
            }
            None => {
                tracing::error!("the stations' file is damaged: put aside, a new list begins");
                let _ = std::fs::rename(p, p.with_extension("bad"));
            }
        }
        s
    }

    fn free(&self) -> u32 {
        self.list.iter().map(|s| s.id).max().unwrap_or(0) + 1
    }

    /// A change, and to the flash; without the flash there is no change.
    fn change<T>(&mut self, f: impl FnOnce(&mut Store) -> Result<T, &'static str>) -> Result<T, &'static str> {
        let was = self.list.clone();
        let r = f(self)?;
        if was == self.list {
            return Ok(r);
        }
        if let Some(p) = &self.path {
            let list: Vec<Value> = self.list.iter().map(Station::to_json).collect();
            let text = json!({ "stations": list }).to_string();
            if let Err(e) = zd1_sys::write_private(&p.to_string_lossy(), &text) {
                tracing::error!(%e, "the stations can't be kept");
                self.list = was;
                return Err("storage");
            }
        }
        self.changes += 1;
        Ok(r)
    }

    pub fn get(&self, id: u32) -> Option<&Station> {
        self.list.iter().find(|s| s.id == id)
    }
    pub fn find(&self, like: &Station) -> Option<&Station> {
        self.list.iter().find(|s| s.same(like))
    }
    pub fn preset(&self, place: u8) -> Option<&Station> {
        self.list.iter().find(|s| place != 0 && s.preset == place)
    }

    /// Kept, at the end; the first ones get the source key's free places by themselves.
    pub fn add(&mut self, s: Station) -> Result<Station, &'static str> {
        if let Some(had) = self.find(&s) {
            return Ok(had.clone());
        }
        if self.list.len() >= MOST {
            return Err("full");
        }
        let preset = (1..=PLACES).find(|p| self.preset(*p).is_none()).unwrap_or(0);
        let s = Station { id: self.free(), preset, ..s };
        self.change(|t| {
            t.list.push(s.clone());
            Ok(s)
        })
    }

    pub fn remove(&mut self, id: u32) -> Result<(), &'static str> {
        self.change(|t| {
            t.list.retain(|s| s.id != id);
            Ok(())
        })
    }

    /// On the source key's `place` (0: on none), whoever was there gone from it.
    pub fn place(&mut self, id: u32, place: u8) -> Result<(), &'static str> {
        self.get(id).filter(|_| place <= PLACES).ok_or("unknown")?;
        self.change(|t| {
            for s in &mut t.list {
                if s.id == id {
                    s.preset = place;
                } else if s.preset == place {
                    s.preset = 0;
                }
            }
            Ok(())
        })
    }

    pub fn rename(&mut self, id: u32, name: &str) -> Result<(), &'static str> {
        let name = tidy(name, 100);
        if name.is_empty() {
            return Err("name");
        }
        self.edit(id, |s| s.name = name)
    }
    pub fn moved(&mut self, id: u32, url: &str) -> Result<(), &'static str> {
        self.edit(id, |s| s.url = url.into())
    }
    fn edit(&mut self, id: u32, f: impl FnOnce(&mut Station)) -> Result<(), &'static str> {
        self.change(|t| t.list.iter_mut().find(|s| s.id == id).map(f).ok_or("unknown"))
    }

    /// Ahead of all the others.
    pub fn first(&mut self, id: u32) -> Result<(), &'static str> {
        self.change(|t| {
            let i = t.list.iter().position(|s| s.id == id).ok_or("unknown")?;
            t.list[..=i].rotate_right(1);
            Ok(())
        })
    }

    /// The one `by` places on from `now`, around; not one of ours: the first.
    pub fn next(&self, now: Option<&Station>, by: isize) -> Option<&Station> {
        let n = self.list.len() as isize;
        let at = now.and_then(|s| self.list.iter().position(|o| o.same(s)));
        let i = at.map_or(0, |i| (i as isize + by).rem_euclid(n.max(1)));
        self.list.get(i as usize)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn station(n: u32) -> Station {
        Station::from_json(&json!({ "name": format!("S{n}"), "url": format!("http://s{n}.example/") })).unwrap()
    }

    #[test]
    fn kept_in_order_with_their_places() {
        let dir = std::env::temp_dir().join(format!("denon-radio-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&dir);
        let path = Some(dir.join("radio/stations.json"));
        let mut s = Store::open(path.clone());
        for n in 1..=4 {
            s.add(station(n)).unwrap();
        }
        assert_eq!(s.add(station(2)).unwrap().id, 2, "had already");
        let look = |s: &Store| s.list.iter().map(|s| (s.id, s.preset)).collect::<Vec<_>>();
        assert_eq!(look(&s), [(1, 1), (2, 2), (3, 3), (4, 0)]);
        s.place(4, 1).unwrap();
        s.first(3).unwrap();
        s.remove(2).unwrap();
        assert_eq!(look(&Store::open(path.clone())), [(3, 3), (1, 0), (4, 1)]);
        assert_eq!(s.add(station(5)).unwrap().preset, 2);
        assert_eq!(s.place(99, 1), Err("unknown"));
        assert_eq!(s.next(Some(&station(3)), -1).unwrap().id, 5);
        assert_eq!(s.next(Some(&station(9)), 1).unwrap().id, 3);
        assert_eq!(Store::default().next(None, 1), None);
        // half a file: the list begins anew and the file is still there to look at
        std::fs::write(path.as_ref().unwrap(), "{\"stations\":[{").unwrap();
        assert!(Store::open(path.clone()).list.is_empty());
        assert!(dir.join("radio/stations.bad").exists());
        // no flash, no change
        std::fs::remove_dir_all(&dir).unwrap();
        std::fs::write(&dir, "").unwrap();
        assert_eq!(s.remove(3), Err("storage"));
        assert!(s.get(3).is_some());
        std::fs::remove_file(&dir).unwrap();
    }

    #[test]
    fn what_comes_from_outside() {
        let j = |v: Value| Station::from_json(&v);
        assert!(j(json!({ "url": "file:///etc/shadow" })).is_none());
        assert!(j(json!({ "url": "x".repeat(2000) })).is_none());
        assert!(j(json!({ "name": "no address" })).is_none());
        let s = j(json!({ "url": " http://a.example:8000/x ", "uuid": "../../etc", "preset": 9 })).unwrap();
        assert_eq!((&*s.name, &*s.uuid, s.preset, s.nameless()), ("a.example", "", 0, true));
    }
}
