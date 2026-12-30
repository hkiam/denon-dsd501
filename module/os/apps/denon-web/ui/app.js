// The Denon Cocoon's page. No library, nothing from elsewhere: the speaker serves all of it.
"use strict";

// ---- hashes: a page without https has no crypto.subtle ----

const bytes = (s) => new TextEncoder().encode(s);
const cat = (...a) => { const r = new Uint8Array(a.reduce((n, x) => n + x.length, 0)); let i = 0; for (const x of a) { r.set(x, i); i += x.length; } return r; };
const hex = (b) => Array.from(b, (x) => x.toString(16).padStart(2, "0")).join("");
const rotr = (x, n) => (x >>> n) | (x << (32 - n));

/** The message with its padding, as 32-bit words. */
function words(m) {
  const n = ((m.length + 8) >> 6) + 1, v = new DataView(new ArrayBuffer(n * 64));
  m.forEach((b, i) => v.setUint8(i, b));
  v.setUint8(m.length, 0x80);
  v.setUint32(n * 64 - 4, m.length * 8);
  return Uint32Array.from({ length: n * 16 }, (_, i) => v.getUint32(i * 4));
}
function out(h) { const v = new DataView(new ArrayBuffer(h.length * 4)); h.forEach((x, i) => v.setUint32(i * 4, x)); return new Uint8Array(v.buffer); }

const K = [], H0 = [];
for (let p = 2; K.length < 64; p++) {
  let prime = true;
  for (let d = 2; d * d <= p; d++) if (p % d === 0) prime = false;
  if (!prime) continue;
  const frac = (x) => ((x - Math.floor(x)) * 2 ** 32) | 0;
  if (H0.length < 8) H0.push(frac(Math.sqrt(p)));
  K.push(frac(Math.cbrt(p)));
}
function sha256(m) {
  const h = Int32Array.from(H0), M = words(m), w = new Int32Array(64);
  for (let o = 0; o < M.length; o += 16) {
    for (let i = 0; i < 64; i++) {
      if (i < 16) w[i] = M[o + i];
      else {
        const a = w[i - 15], b = w[i - 2];
        w[i] = w[i - 16] + (rotr(a, 7) ^ rotr(a, 18) ^ (a >>> 3)) + w[i - 7] + (rotr(b, 17) ^ rotr(b, 19) ^ (b >>> 10));
      }
    }
    let [a, b, c, d, e, f, g, k] = h;
    for (let i = 0; i < 64; i++) {
      const t = (k + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i]) | 0;
      const u = ((rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c))) | 0;
      k = g; g = f; f = e; e = (d + t) | 0; d = c; c = b; b = a; a = (t + u) | 0;
    }
    [a, b, c, d, e, f, g, k].forEach((x, i) => { h[i] += x; });
  }
  return out(h);
}
function sha1(m) {
  const h = Int32Array.of(0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0), M = words(m), w = new Int32Array(80);
  for (let o = 0; o < M.length; o += 16) {
    for (let i = 0; i < 80; i++) w[i] = i < 16 ? M[o + i] : rotr(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 31);
    let [a, b, c, d, e] = h;
    for (let i = 0; i < 80; i++) {
      const f = i < 20 ? ((b & c) | (~b & d)) + 0x5a827999 : i < 40 ? (b ^ c ^ d) + 0x6ed9eba1
        : i < 60 ? ((b & c) | (b & d) | (c & d)) + 0x8f1bbcdc : (b ^ c ^ d) + 0xca62c1d6;
      const t = (rotr(a, 27) + f + e + w[i]) | 0;
      e = d; d = c; c = rotr(b, 2); b = a; a = t;
    }
    [a, b, c, d, e].forEach((x, i) => { h[i] += x; });
  }
  return out(h);
}
function hmac(hash, key, m) {
  if (key.length > 64) key = hash(key);
  const pad = (x) => Uint8Array.from({ length: 64 }, (_, i) => (key[i] || 0) ^ x);
  return hash(cat(pad(0x5c), hash(cat(pad(0x36), m))));
}
/** The key of a WPA2 network: PBKDF2 of the passphrase, 4096 rounds, 32 bytes. */
function wpaKey(pass, ssid) {
  const key = bytes(pass);
  const block = (n) => {
    let u = hmac(sha1, key, cat(bytes(ssid), Uint8Array.of(0, 0, 0, n)));
    const r = u.slice();
    for (let i = 1; i < 4096; i++) { u = hmac(sha1, key, u); for (let j = 0; j < 20; j++) r[j] ^= u[j]; }
    return r;
  };
  return hex(cat(block(1), block(2)).slice(0, 32));
}
/** sha256-crypt, as /etc/shadow has it. `setting`: `$5$SALT$` or `$5$rounds=N$SALT$`. */
function crypt(pass, setting) {
  const m = /^\$5\$(?:rounds=(\d+)\$)?([^$]{1,16})\$/.exec(setting), rounds = +(m[1] || 5000);
  const p = bytes(pass), s = bytes(m[2]), n = p.length;
  const fill = (b, len) => Uint8Array.from({ length: len }, (_, i) => b[i % 32]);
  const b = sha256(cat(p, s, p)), first = [p, s, fill(b, n)];
  for (let i = n; i > 0; i >>= 1) first.push(i & 1 ? b : p);
  let a = sha256(cat(...first));
  const P = fill(sha256(cat(...Array(n).fill(p))), n), S = fill(sha256(cat(...Array(16 + a[0]).fill(s))), s.length);
  for (let i = 0; i < rounds; i++) a = sha256(cat(i & 1 ? P : a, i % 3 ? S : [], i % 7 ? P : [], i & 1 ? a : P));
  const abc = "./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
  let r = "";
  const put = (x, y, z, k) => { for (let v = (x << 16) | (y << 8) | z; k--; v >>= 6) r += abc[v & 63]; };
  for (let i = 0, t = [0, 10, 20]; i < 10; i++, t = [t[1] + 11, t[2] + 11, t[0] + 1].map((x, j) => [t[2] + 1, t[0] + 1, t[1] + 1][j])) put(a[t[0]], a[t[1]], a[t[2]], 4);
  put(0, a[31], a[30], 3);
  return m[0] + r;
}
const newSetting = () => {
  const abc = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789./";
  return "$5$" + Array.from(crypto.getRandomValues(new Uint8Array(16)), (x) => abc[x & 63]).join("") + "$";
};
const proof = (hash, nonce) => hex(hmac(sha256, bytes(hash), bytes(nonce)));

if (typeof module !== "undefined") module.exports = { sha1, sha256, hmac, wpaKey, crypt, hex, bytes };
else start();

function start() {

// ---- small things ----

const app = document.getElementById("app"), root = document.documentElement;

function h(tag, props, ...kids) {
  const e = tag === "svg" || tag === "path" || tag === "g" ? document.createElementNS("http://www.w3.org/2000/svg", tag) : document.createElement(tag);
  for (const [k, v] of Object.entries(props || {})) {
    if (v == null || v === false) continue;
    if (k.startsWith("on")) e.addEventListener(k.slice(2), v);
    else if (k === "value" || k === "checked" || k === "disabled") e[k] = v;
    else e.setAttribute(k, v === true ? "" : v);
  }
  e.append(...kids.flat().filter((k) => k != null && k !== false));
  return e;
}
const ICONS = {
  gear: "M4 7h9M19 7h1M4 17h1M11 17h9M13 7a3 3 0 1 0 6 0a3 3 0 1 0-6 0M5 17a3 3 0 1 0 6 0a3 3 0 1 0-6 0",
  back: "M15 5l-7 7 7 7", next: "M9 5l7 7-7 7", play: "M8 5v14l11-7z", pause: "M8 5v14M16 5v14",
  prev: "M18 6v12l-9-6zM6 6v12", skip: "M6 6v12l9-6zM18 6v12",
  loud: "M4 9.5v5h3.5L12 18.5v-13L7.5 9.5zM15.5 9a4 4 0 0 1 0 6M18 6.5a8 8 0 0 1 0 11", mute: "M4 9.5v5h3.5L12 18.5v-13L7.5 9.5zM16 9.5l5 5M21 9.5l-5 5",
  moon: "M19.5 14.5A8 8 0 0 1 9.5 4.5a8 8 0 1 0 10 10z", power: "M12 3.5v8M6.8 7a7.5 7.5 0 1 0 10.4 0",
  search: "M10.5 4a6.5 6.5 0 1 0 0 13a6.5 6.5 0 1 0 0-13M15.5 15.5L20 20", star: "M12 4l2.5 5.1 5.6.8-4 4 .9 5.6-5-2.7-5 2.7.9-5.6-4-4 5.6-.8z",
  dots: "M12 5.5v.01M12 12v.01M12 18.5v.01", radio: "M4 9h16v11H4zM7 9l9-5M8 14.5a2 2 0 1 0 4 0a2 2 0 1 0-4 0M15.5 13h1.5M15.5 16h1.5",
  lock: "M6 11h12v9H6zM8.5 11V8a3.5 3.5 0 0 1 7 0v3", check: "M5 12.5l4.5 4.5L19 7.5",
};
const icon = (n) => h("svg", { class: "i", viewBox: "0 0 24 24", "aria-hidden": "true" }, h("path", { d: ICONS[n] }));

let toastTimer;
function toast(text) {
  const t = document.getElementById("toast");
  t.textContent = text;
  t.classList.add("on");
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => t.classList.remove("on"), 3500);
}
const wait = (ms) => new Promise((r) => setTimeout(r, ms));

// ---- the speaker ----

let hello = {}, live = null, cfg = null, online = true;
/** What the page shown wants on each new state. */
let watchers = [];
const watch = (f) => { watchers.push(f); if (live) f(live); };

async function raw(path, body) {
  const o = body ? { method: "POST", headers: { "X-Denon": "1", "Content-Type": "application/json" }, body: JSON.stringify(body) } : {};
  let r;
  try { r = await fetch("/api/" + path, o); } catch { throw Object.assign(new Error("Der Lautsprecher antwortet nicht."), { status: 0 }); }
  const json = (r.headers.get("content-type") || "").includes("json");
  const v = json ? await r.json() : await r.text();
  if (!r.ok) throw Object.assign(new Error((json && v.error) || "Fehler " + r.status), { status: r.status });
  return v;
}
/** As `raw`; asks for the password when it takes one. */
async function api(path, body) {
  try { return await raw(path, body); } catch (e) {
    if (e.status !== 401) throw e;
    if (!(await login())) throw Object.assign(new Error("Dafür ist eine Anmeldung nötig."), { cancelled: true });
    return raw(path, body);
  }
}
const run = async (path, body, done) => {
  try { const v = await api(path, body); if (done) toast(done); return v || true; } catch (e) { toast(e.message); return null; }
};
const act = (key, value) => run("do", { key, value: String(value) });
async function change(key, value, done = "Gespeichert") {
  const ok = await run("set", { key, value: String(value) }, done);
  if (ok) await load();
  return ok;
}
async function load() { cfg = await api("settings"); return cfg; }

/** The speaker's state as it changes, while the page is in sight: a browser has six connections for all its pages from
 * here, and one kept open by each page out of sight leaves none for the rest. */
let es = null, wanted = false;
function hush() {
  if (es) es.close();
  es = null;
}
function listen() {
  hush();
  wanted = true;
  if (document.hidden) return;
  const mine = es = new EventSource("/api/live");
  es.onmessage = (m) => { online = true; live = JSON.parse(m.data) || {}; look(); watchers.forEach((f) => f(live)); };
  es.onerror = () => {
    if (online) { online = false; watchers.forEach((f) => f(live || {})); }
    if (mine.readyState === 2) setTimeout(async () => { // refused: the password, or it restarts
      if (es !== mine) return;
      try { hello = await raw("hello"); if (!hello.operate) return route(); } catch { /* still away */ }
      if (es === mine) listen();
    }, 2500);
  };
}
document.addEventListener("visibilitychange", () => {
  if (document.hidden) hush();
  else if (wanted) listen();
});

const themes = matchMedia("(prefers-color-scheme: dark)");
function look() {
  const t = localStorage.getItem("theme") || "auto";
  root.dataset.theme = t === "auto" ? (themes.matches ? "dark" : "light") : t;
  document.querySelector("meta[name=theme-color]").content = getComputedStyle(root).getPropertyValue("--bg").trim();
}
themes.addEventListener("change", look);

// ---- dialogs ----

function dialog(build) {
  return new Promise((done) => {
    const d = h("dialog");
    const close = (v) => { d.close(); d.remove(); done(v); };
    d.addEventListener("cancel", (e) => { e.preventDefault(); close(null); });
    d.append(...build(close));
    document.body.append(d);
    d.showModal();
  });
}
const ask = (title, text, yes, bad) => dialog((close) => [
  h("h1", {}, title), h("p", {}, text),
  h("div", { class: "btns" },
    h("button", { class: "btn" + (bad ? " bad" : ""), onclick: () => close(true) }, yes),
    h("button", { class: "btn alt", onclick: () => close(false) }, "Abbrechen")),
]);
const field = (label, props) => {
  const input = h("input", { autocapitalize: "off", autocorrect: "off", spellcheck: "false", ...props });
  return Object.assign(h("label", { class: "field" }, h("span", {}, label), input), { input });
};
/** What proves that `password` is the speaker's. */
async function prove(password) {
  const s = await raw("login", {});
  return { nonce: s.nonce, proof: proof(crypt(password, s.setting), s.nonce) };
}
let asking;
function login() {
  return asking ||= dialog((close) => {
    const pw = field("Passwort", { type: "password", autocomplete: "current-password" }), err = h("p", { class: "err", hidden: true, role: "alert" });
    const fail = (t) => { err.textContent = t; err.hidden = false; };
    const go = async (e) => {
      e.preventDefault();
      try { await raw("login", await prove(pw.input.value)); hello = await raw("hello"); close(true); } catch (x) { fail(x.message); pw.input.select(); }
    };
    const forgot = async () => {
      close(false);
      forgotten();
    };
    return [
      h("h1", {}, "Anmelden"), h("p", {}, "Ab Werk lautet das Passwort „denon“."),
      h("form", { onsubmit: go }, pw, err, h("div", { class: "btns" },
        h("button", { class: "btn", type: "submit" }, "Anmelden"),
        h("button", { class: "btn alt", type: "button", onclick: forgot }, "Passwort vergessen"))),
    ];
  }).finally(() => { asking = null; });
}
const forgotten = () => dialog((close) => {
  const text = h("p", {}, "Du kannst das Passwort auf „denon“ zurücksetzen, wenn du am Lautsprecher stehst. Nach dem Start hast du 30 Sekunden, um dort Play/Pause zu drücken. Alle anderen Einstellungen bleiben.");
  const go = h("button", { class: "btn", onclick: async () => {
    go.disabled = true;
    text.textContent = "Drücke jetzt Play/Pause am Lautsprecher …";
    try {
      await raw("forgot", {});
      text.textContent = "Das Passwort lautet wieder „denon“.";
      go.remove();
    } catch (e) { text.textContent = e.message; go.disabled = false; }
  } }, "Starten");
  return [h("h1", {}, "Passwort vergessen"), text, h("div", { class: "btns" }, go, h("button", { class: "btn alt", onclick: () => close() }, "Schließen"))];
});

// ---- operating ----

const PLAYERS = { airplay: "AirPlay", spotify: "Spotify", bluetooth: "Bluetooth", snapcast: "Snapcast", radio: "Internetradio" };
// around the speaker in cocoon.webp: from behind its foot, clockwise
const RING = "M400 410C386 410 374 410 360 410C346 410 332 410 316 410C300 410 284 411 263 410C243 410 217 413 191 409C166 405 136 398 111 385C86 372 59 352 43 330C28 308 21 277 18 251C15 224 17 195 25 169C32 143 44 116 62 95C79 75 107 58 131 47C155 35 183 30 206 26C229 21 249 20 267 18C286 16 302 15 317 14C332 13 346 12 360 12C373 11 386 11 400 11C413 11 426 11 439 12C453 12 467 13 482 14C497 15 513 16 532 18C550 20 570 21 593 26C616 30 644 35 668 47C692 58 720 75 737 95C755 116 767 143 774 169C782 195 784 224 781 251C778 277 771 308 756 330C740 352 713 372 688 385C663 398 633 405 608 409C582 413 556 410 536 410C515 411 499 410 483 410C467 410 453 410 439 410C425 410 413 410 400 410Z";

/** The speaker: its picture, what its display says (longer than the glass: it runs through, as there), the volume round it. */
function cocoon() {
  const s = document.createElementNS("http://www.w3.org/2000/svg", "svg");
  s.setAttribute("viewBox", "0 0 800 428");
  s.setAttribute("class", "cocoon");
  s.setAttribute("role", "img");
  s.innerHTML = `<path class="track" pathLength="100" d="${RING}"/><path class="level" pathLength="100" d="${RING}"/>
<image href="/cocoon.webp" x="30" y="24" width="740" height="399"/>
<svg x="332" y="252" width="142" height="50" viewBox="0 0 142 50"><text y="34"></text></svg>`;
  const text = s.querySelector("text"), level = s.querySelector(".level");
  let said;
  const fit = () => {
    const w = text.getBBox().width, over = w > 142;
    text.setAttribute("x", over ? 4 : 71 - w / 2);
    text.classList.toggle("runs", over);
    text.style.setProperty("--way", `${134 - w}px`);
    text.style.animationDuration = `${4 + (w - 134) / 22}s`;
  };
  s.show = (...lines) => {
    const t = lines.filter(Boolean).join(" · ");
    if (t === said) return;
    said = t;
    text.textContent = t;
    s.setAttribute("aria-label", "Denon Cocoon, im Display: " + t);
    requestAnimationFrame(fit); // measured once it is on the page
  };
  s.level = (p, muted) => { level.style.strokeDasharray = `${p * 0.81} 200`; level.style.visibility = p > 0 ? "" : "hidden"; s.classList.toggle("muted", muted); };
  return s;
}

/** A slider that sends while it moves, and doesn't jump back to what the speaker last said. */
function slider(props, send, shown) {
  const e = h("input", { type: "range", ...props });
  let held = 0, sent = 0, timer;
  const paint = () => { e.style.setProperty("--p", ((e.value - e.min) / (e.max - e.min)) * 100 + "%"); shown?.(+e.value); };
  e.addEventListener("input", () => {
    held = Date.now() + 1800;
    paint();
    clearTimeout(timer);
    timer = setTimeout(() => { sent = Date.now(); send(+e.value); }, Math.max(0, 140 - (Date.now() - sent)));
  });
  e.show = (v) => { if (Date.now() > held && v != null) { e.value = v; paint(); } };
  paint();
  return e;
}
function segments(label, items, pick) {
  const b = items.map(([v, t]) => h("button", { "aria-pressed": "false", onclick: () => { e.show(v); pick(v); } }, t));
  const e = h("div", { class: "seg", role: "group", "aria-label": label }, b);
  e.show = (v) => b.forEach((x, i) => x.setAttribute("aria-pressed", String(items[i][0] === v)));
  return e;
}

function operate() {
  let muted = false, on = true;
  const name = h("h1"), pic = cocoon(), what = h("div", { class: "what" }), num = h("output");
  const playIcon = h("span", {}, icon("play")), main = h("button", { class: "round main", "aria-label": "Wiedergabe", onclick: () => act("press", "playpause") }, playIcon);
  const vol = slider({ min: 0, max: 100, "aria-label": "Lautstärke" }, (v) => act("volume", v), (v) => { num.textContent = v; pic.level(v, muted); });
  const mute = h("button", { class: "round", "aria-label": "Stumm", onclick: () => act("mute", muted ? "off" : "on") }, icon("loud"));
  const src = segments("Quelle", [["net", "Netzwerk"], ["bluetooth", "Bluetooth"], ["aux", "AUX"]], (v) => act("source", v));
  const sleep = h("span", {}, "Sleeptimer"), power = h("span", {}, "Ausschalten");
  const note = h("div", { class: "note", hidden: true });
  const askSleep = async () => {
    const v = await dialog((close) => [h("h1", {}, "Sleeptimer"), h("p", {}, "Der Lautsprecher schaltet sich danach aus."),
      h("div", { class: "btns" }, [15, 30, 45, 60, 90].map((n) => h("button", { class: "btn alt", onclick: () => close(n) }, n + " min")),
        h("button", { class: "btn alt", onclick: () => close(0) }, "Aus"))]);
    if (v != null && await act("sleep", v)) toast(v ? `Schaltet in ${v} Minuten aus` : "Sleeptimer aus");
  };
  const toggle = async () => {
    if (on && live?.panel?.netstandby === "off" && !(await ask("Ausschalten?", "Netzwerk-Standby ist aus. Danach ist diese Seite erst wieder erreichbar, wenn du den Lautsprecher am Gerät einschaltest.", "Ausschalten"))) return;
    act("power", on ? "off" : "on");
  };
  const say = (text, ...more) => { note.replaceChildren(h("span", {}, text), ...more); note.hidden = false; };

  watch((s) => {
    const p = s.panel || {}, now = s.now || {}, line = p.source && !["net", "other", "bluetooth", "preset1", "preset2", "preset3"].includes(p.source);
    const r = s.front === "radio" && s.radio?.station ? s.radio : null; // on the speaker's source for Bluetooth, or one of its presets
    const bt = p.source === "bluetooth" && !r, stick = s.bluetooth;
    name.textContent = s.name || "Denon Cocoon";
    document.title = s.name || "Denon Cocoon";
    muted = p.mute === "on";
    on = p.power !== "off";
    vol.show(s.volume);
    pic.level(+vol.value, muted);
    pic.classList.toggle("off", !on);
    mute.setAttribute("aria-pressed", String(muted));
    mute.replaceChildren(icon(muted ? "mute" : "loud"));
    src.show(line || bt ? p.source : "net");
    src.lastChild.previousSibling.hidden = !bt && !(stick && +stick.phones) && stick?.adapter !== "on"; // nobody has a stick
    const playing = r ? sounds(r) : s.front_state === "playing", who = PLAYERS[s.front];
    playIcon.replaceChildren(icon(playing ? "pause" : "play"));
    main.setAttribute("aria-label", playing ? "Pause" : "Wiedergabe");
    // the display's lines, then what stands below in full: only what is more than those
    const shown = !on ? ["Standby"]
      : line ? [{ aux: "AUX", usb: "USB", dock: "Dock" }[p.source] || p.source]
      : now.title ? [now.title, now.artist]
      : who && s.front_state !== "stopped" ? [who]
      : [bt ? "Bluetooth" : "Cocoon"];
    pic.show(...shown);
    const [a, b, c] = on && !line && r ? (r.title && r.state === "playing" ? [r.title, r.station.name, who] : [r.station.name, doing(r) || "Live", who])
      : on && !line && now.title ? [now.title, now.artist, who || now.who]
      : on && bt && shown[0] === "Bluetooth" && !playing ? (stick?.peer ? ["Verbunden", stick.peer] : ["Bereit", stick?.adapter === "on" ? "Bluetooth, AirPlay oder Spotify" : "Der Bluetooth-Stick meldet sich nicht"])
      : on && shown[0] === "Cocoon" ? ["Bereit", s.radio ? "AirPlay, Spotify oder Radio" : "AirPlay, Spotify oder Snapcast"]
      : on && !line ? [who, playing ? "spielt" : "Pause"] : [shown[0]];
    what.replaceChildren(h("strong", {}, a || ""), h("span", {}, b || ""), h("small", {}, c || ""));
    sleep.textContent = +p.sleep ? `Noch ${p.sleep} min` : "Sleeptimer";
    power.textContent = on ? "Ausschalten" : "Einschalten";
    if (!online) say("Keine Verbindung zum Lautsprecher. Ich versuche es weiter.");
    else if (s.link === false) say("Der Lautsprecher startet noch.");
    else if (s.wifi === "idle" && !s.eth_link) say("Noch kein WLAN eingerichtet.", h("a", { href: "#/settings/network/wifi" }, "Einrichten"));
    else if (s.eth_link && s.wifi === "idle" && !localStorage.getItem("nowifi")) say("Der Lautsprecher hängt am Kabel. WLAN ist noch nicht eingerichtet.", h("a", { href: "#/settings/network/wifi" }, "Einrichten"));
    else if (p.answers === "off") say("Das Bedienteil meldet sich nicht. Vielleicht ist der Lautsprecher aus.", h("button", { onclick: () => act("power", "on") }, "Einschalten"));
    else note.hidden = true;
  });

  app.replaceChildren(h("div", { class: "play" },
    h("header", { class: "top" }, name, h("a", { class: "round", href: "#/settings", "aria-label": "Einstellungen" }, icon("gear"))),
    note, h("div", { class: "stage" }, pic, what),
    h("div", { class: "keys" },
      h("button", { class: "round", "aria-label": "Zurück", onclick: () => act("press", "prev") }, icon("prev")), main,
      h("button", { class: "round", "aria-label": "Weiter", onclick: () => act("press", "next") }, icon("skip"))),
    h("div", { class: "vol" }, mute, vol, num), strip(),
    h("div", { class: "foot" }, src,
      h("div", {}, h("button", { class: "quiet", onclick: askSleep }, icon("moon"), sleep), h("button", { class: "quiet", onclick: toggle }, icon("power"), power)))));
}

// ---- the internet radio ----

const TROUBLE = {
  net: "Der Sender antwortet nicht.", busy: "Der Sender ist gerade überlastet.", gone: "Den Sender gibt es unter seiner Adresse nicht mehr.",
  format: "Das Format dieses Senders kann der Lautsprecher nicht abspielen.", tls: "Das Zertifikat des Senders ist ungültig.",
  clock: "Der Lautsprecher kennt die Uhrzeit noch nicht. Versuche es gleich noch einmal.", address: "Die Adresse des Senders stimmt nicht.",
};
const sounds = (r) => ["connecting", "playing", "reconnecting"].includes(r?.state);
/** What the radio is doing, if that isn't plain playing. */
const doing = (r) => ({ connecting: r.trouble ? (TROUBLE[r.trouble] + " Neuer Versuch …") : "Verbindet …", reconnecting: "Verbindung unterbrochen, ich versuche es weiter …", paused: "Pause", error: TROUBLE[r.trouble] || "Der Sender ist nicht erreichbar." })[r.state];
const same = (a, b) => !!a && !!b && (a.url === b.url || (!!a.uuid && a.uuid === b.uuid));
const radio = (what, more) => run("radio", { do: what, ...more });
/** A tap on a station: plays it, or if it is the one, stops and goes on. */
const tapped = (s) => {
  const r = live?.radio;
  return radio(same(r?.station, s) && sounds(r) ? "pause" : "play", s.id ? { id: s.id } : { station: s });
};

/** The stations kept on the speaker, for whoever shows them: again each time the list is another. */
let kept = [], keptIs = null;
function keeps(show) {
  show();
  watch((s) => {
    if (!s.radio) { keptIs = null; return; }
    if (s.radio.stations === keptIs) return;
    keptIs = s.radio.stations;
    raw("radio").then((v) => { kept = v.stations; show(); }, () => { keptIs = null; });
  });
}

function avatar(s) {
  const letters = s.name.replace(/[^\p{L}\p{N} ]/gu, " ").trim().split(/\s+/);
  const e = h("span", { class: "ava", "aria-hidden": "true" }, h("b", {}, ((letters[0] || "?")[0] + (/^\d/.test(letters[1] || "") ? letters[1].slice(0, 2) : (letters[1] || "")[0] || "")).toUpperCase()), h("i"), h("i"), h("i"));
  let hue = 0;
  for (const c of s.name) hue = (hue * 31 + c.codePointAt(0)) % 360;
  e.style.setProperty("--h", hue);
  return e;
}
/** Marks the station that plays, wherever it is shown. */
const marks = (e, s) => { e.mark = (r) => { const on = same(r?.station, s); e.classList.toggle("on", on && r.state !== "idle"); e.classList.toggle("moves", on && r.state === "playing"); e.classList.toggle("waits", on && ["connecting", "reconnecting"].includes(r.state)); }; e.mark(live?.radio); return e; };

/** The main page's row of stations: one tap and it plays. */
function strip() {
  const list = h("div", { class: "strip" }), e = h("section", { class: "stations", "aria-label": "Internetradio", hidden: true }, list);
  keeps(() => {
    list.replaceChildren(
      ...kept.map((s) => marks(h("button", { class: "chip", onclick: () => tapped(s) }, avatar(s), h("span", {}, s.name)), s)),
      h("a", { class: "chip more", href: "#/radio" }, icon(kept.length ? "search" : "radio"), h("span", {}, kept.length ? "Sender" : "Internetradio: Sender suchen")));
  });
  watch((s) => { e.hidden = !s.radio; for (const c of list.children) c.mark?.(s.radio); });
  return e;
}

// radio-browser.info: a list of the world's stations, kept by volunteers on several servers. The phone asks it, not the speaker.
const BROWSERS = ["de1", "de2", "fi1", "at1", "all"];
const LANDS = [["DE", "Deutschland"], ["AT", "Österreich"], ["CH", "Schweiz"], ["FR", "Frankreich"], ["GB", "Großbritannien"], ["IT", "Italien"], ["NL", "Niederlande"], ["PL", "Polen"], ["ES", "Spanien"], ["TR", "Türkei"], ["US", "USA"], ["", "Weltweit"]];
const GENRES = [["", "Beliebt"], ["news", "Nachrichten"], ["pop", "Pop"], ["rock", "Rock"], ["schlager", "Schlager"], ["classical", "Klassik"], ["jazz", "Jazz"], ["80s", "80er"], ["oldies", "Oldies"], ["electronic", "Elektronisch"], ["chillout", "Entspannt"], ["kids", "Kinder"]];
let browser = Math.floor(Math.random() * 4);
async function browse(q, signal) {
  const query = new URLSearchParams({ hidebroken: "true", order: "clickcount", reverse: "true", limit: "120", ...q });
  for (let i = 0; i < BROWSERS.length; i++) {
    const at = (browser + i) % BROWSERS.length, slow = new AbortController(), stop = () => slow.abort();
    const timer = setTimeout(stop, 6000);
    signal.addEventListener("abort", stop);
    try {
      const r = await fetch(`https://${BROWSERS[at]}.api.radio-browser.info/json/stations/search?${query}`, { signal: slow.signal, referrerPolicy: "no-referrer", credentials: "omit" });
      if (!r.ok) continue;
      const all = await r.json();
      browser = at;
      return found(all);
    } catch { if (signal.aborted) throw new Error("überholt"); } finally { clearTimeout(timer); signal.removeEventListener("abort", stop); }
  }
  throw new Error(navigator.onLine === false ? "Dein Handy ist offline." : "Die Senderliste ist nicht erreichbar. Vielleicht fehlt gerade das Internet.");
}
/** A name without what it says of its stream: "Eins | MP3 128k". */
const plain = (n) => { const s = n.replace(/\s+/g, " ").trim(); return s.replace(/[\s|([-]*\b(?:(?:mp3|aac\+?)\s*)?\d{2,3}\s*(?:k|kbps|kbits?|kbit\/s|aac|mp3)\b[\s)\]]*$/i, "") || s; };
/** What the speaker can play of it, each once. */
function found(all) {
  const had = new Set(), names = new Map(LANDS);
  return all.filter((s) => !s.hls && /^(MP3|AAC\+?)$/.test(s.codec)).map((s) => ({
    // its own address, not where that led once: some lead to one that is good for a day
    uuid: s.stationuuid, name: plain(s.name || ""), url: s.url || s.url_resolved,
    about: (s.countrycode === lands && s.state) || names.get(s.countrycode) || s.countrycode || "",
    tech: [s.codec, s.bitrate > 0 && s.bitrate < 1000 && s.bitrate + " kbit/s"].filter(Boolean).join(", "), land: s.countrycode,
  })).filter((s) => s.name && /^https?:/.test(s.url) && !had.has(s.url) && !had.has(s.name.toLowerCase()) && had.add(s.url) && had.add(s.name.toLowerCase()));
}

/** What to do with a kept station. */
const manage = (s) => dialog((close) => {
  const place = segments("Platz auf der Quellentaste", [[1, "1"], [2, "2"], [3, "3"], [0, "Keiner"]], (p) => radio("preset", { id: s.id, place: p }).then((ok) => ok && toast(p ? `${s.name} liegt auf Platz ${p}` : "Von der Quellentaste genommen")));
  place.show(s.preset);
  const rename = async () => { close(); await naming(s); };
  return [h("h1", {}, s.name),
    h("div", { class: "field" }, h("span", {}, "Platz auf der Quellentaste am Lautsprecher"), place),
    h("div", { class: "stack" },
      h("button", { class: "btn alt", onclick: rename }, "Umbenennen"),
      kept[0]?.id !== s.id && h("button", { class: "btn alt", onclick: () => { close(); radio("first", { id: s.id }); } }, "Ganz nach vorn"),
      h("button", { class: "btn alt danger", onclick: async () => { close(); if (await radio("remove", { id: s.id })) toast(`${s.name} entfernt`); } }, "Entfernen"),
      h("button", { class: "btn", onclick: () => close() }, "Fertig"))];
});
const naming = (s) => dialog((close) => {
  const name = field("Name", { value: s.name, maxlength: 100, autocapitalize: "words" });
  return [h("h1", {}, "Umbenennen"), h("form", { onsubmit: async (e) => { e.preventDefault(); if (await radio("rename", { id: s.id, name: name.input.value })) close(); } }, name,
    h("div", { class: "btns" }, h("button", { class: "btn", type: "submit" }, "Speichern"), h("button", { class: "btn alt", type: "button", onclick: () => close() }, "Abbrechen")))];
});
const typed = (url) => dialog((close) => {
  const at = field("Adresse des Senders", { value: url || "", type: "url", inputmode: "url", placeholder: "https://…", required: true }), name = field("Name (freiwillig)", { maxlength: 100, autocapitalize: "words" });
  const err = h("p", { class: "err", hidden: true, role: "alert" });
  const go = async (what) => {
    const station = { url: at.input.value.trim(), name: name.input.value };
    try { await api("radio", { do: what, station }); close(); if (what === "add") toast("Gespeichert"); } catch (e) { err.textContent = e.message; err.hidden = false; }
  };
  return [h("h1", {}, "Eigene Adresse"), h("p", {}, "Die Adresse eines Streams mit MP3 oder AAC, auch als Wiedergabeliste (.m3u, .pls)."),
    h("form", { onsubmit: (e) => { e.preventDefault(); go("play"); } }, at, name, err, h("div", { class: "btns" },
      h("button", { class: "btn", type: "submit" }, "Abspielen"), h("button", { class: "btn alt", type: "button", onclick: () => at.input.reportValidity() && go("add") }, "Speichern"),
      h("button", { class: "btn alt", type: "button", onclick: () => close() }, "Abbrechen")))];
});

let sought = "", genre = "", lands = localStorage.getItem("land") ?? (LANDS.find(([c]) => c && navigator.language.endsWith("-" + c)) || LANDS[0])[0];
function stations() {
  const rows = new Set();
  const row = (s, mine) => {
    const star = mine
      ? h("button", { class: "round", "aria-label": `${s.name} bearbeiten`, onclick: () => manage(s) }, icon("dots"))
      : h("button", { class: "round star", onclick: async () => {
        const had = kept.find((k) => same(k, s));
        if (had) return void (await radio("remove", { id: had.id }) && toast(`${s.name} entfernt`));
        const v = await radio("add", { station: s });
        if (v) toast(v.station.preset ? `Gespeichert, Quellentaste Platz ${v.station.preset}` : "Gespeichert");
      } }, icon("star"));
    const e = marks(h("div", { class: "row station" },
      h("button", { class: "tap", onclick: () => tapped(s) }, avatar(s), label(s.name, [s.about, s.tech].filter(Boolean).join(" · "))),
      mine && s.preset > 0 && h("span", { class: "place", "aria-label": `Quellentaste Platz ${s.preset}` }, s.preset), star), s);
    e.kept = () => { if (mine) return; const k = kept.some((x) => same(x, s)); star.setAttribute("aria-pressed", String(k)); star.setAttribute("aria-label", k ? `${s.name} entfernen` : `${s.name} speichern`); };
    e.kept();
    rows.add(e);
    return e;
  };

  // ours
  const mine = h("div", { class: "box" }), ours = h("section", {}, title("Meine Sender"), mine);
  const none = h("p", { class: "hint" }, "Tippe bei einem Sender auf den Stern, dann findest du ihn hier und auf der Startseite wieder. Die ersten drei liegen auch auf der Quellentaste am Lautsprecher.");
  keeps(() => {
    for (const r of rows) if (r.parentNode === mine) rows.delete(r);
    mine.replaceChildren(...kept.map((s) => row(s, true)));
    mine.hidden = !kept.length;
    none.hidden = !!kept.length;
    rows.forEach((r) => r.kept());
  });
  ours.append(none);

  // everybody's
  const results = h("div"), say = h("div", { class: "hint", role: "status" });
  let stop = new AbortController(), timer;
  const look = async () => {
    stop.abort();
    stop = new AbortController();
    const mine = stop.signal, q = sought.trim();
    chips.hidden = place.hidden = q.length > 1;
    ours.hidden = q.length > 1;
    head.textContent = q.length > 1 ? "Gefunden" : "Entdecken";
    if (/^https?:\/\//i.test(q)) {
      results.replaceChildren(box(button("Diese Adresse öffnen", () => typed(q))));
      return void (say.textContent = "");
    }
    say.textContent = "Sucht …";
    results.classList.add("old");
    try {
      let l = await browse(q.length > 1 ? { name: q } : { ...(lands && { countrycode: lands }), ...(genre && { tag: genre }) }, mine);
      if (q.length > 1 && lands) l = [...l.filter((s) => s.land === lands), ...l.filter((s) => s.land !== lands)]; // those from here first
      for (const r of rows) if (results.contains(r)) rows.delete(r);
      results.replaceChildren(...[box(l.slice(0, 50).map((s) => row(s, false)))].filter(Boolean));
      say.textContent = l.length ? "" : q.length > 1 ? "Nichts gefunden. Oft hilft ein kürzerer Name." : "Hier gibt es keine passenden Sender.";
    } catch (e) {
      if (mine.aborted) return;
      results.replaceChildren();
      say.replaceChildren(h("div", {}, e.message), h("button", { class: "again", onclick: look }, "Noch einmal suchen"));
    }
    results.classList.remove("old");
  };
  const input = h("input", { type: "search", value: sought, placeholder: "Sender suchen", "aria-label": "Sender suchen", enterkeyhint: "search", autocapitalize: "off", autocorrect: "off", autocomplete: "off", spellcheck: "false",
    oninput: () => { sought = input.value; clearTimeout(timer); timer = setTimeout(look, 350); },
    onkeydown: (e) => { if (e.key === "Enter") { clearTimeout(timer); look(); input.blur(); } } }); // the keyboard goes, the results show
  const head = h("h2", {}, "Entdecken");
  const place = h("select", { class: "land", "aria-label": "Land", onchange: () => { lands = place.value; localStorage.setItem("land", lands); look(); } }, LANDS.map(([v, n]) => h("option", { value: v }, n)));
  place.value = lands;
  const chips = h("div", { class: "strip" }, GENRES.map(([g, n]) => h("button", { class: "chip", "aria-pressed": String(g === genre), onclick: (e) => {
    genre = g;
    for (const c of chips.children) c.setAttribute("aria-pressed", String(c === e.currentTarget));
    look();
  } }, n)));

  // what plays, always in reach
  const text = label("", " "), key = h("button", { class: "round" }), dock = h("div", { class: "dock", hidden: true });
  key.addEventListener("click", () => radio(sounds(live?.radio) ? "pause" : "play"));
  let shown;
  const off = h("div", { class: "note", hidden: true }, h("span", {}, "Das Internetradio ist ausgeschaltet."), h("a", { href: "#/settings/services/radio" }, "Einschalten"));
  const body = h("div", {}, ours, h("div", { class: "found" }, h("div", { class: "lr" }, head, place), chips, say, results,
    box(button("Eigene Adresse eingeben", () => typed())), hint("Die Suche läuft über das freie Verzeichnis radio-browser.info, direkt von deinem Gerät aus.")));
  watch((s) => {
    const r = s.radio;
    off.firstChild.textContent = online ? "Das Internetradio ist ausgeschaltet oder startet gerade." : "Keine Verbindung zum Lautsprecher. Ich versuche es weiter.";
    off.lastChild.hidden = !online;
    off.hidden = online && !!r;
    rows.forEach((e) => e.mark(r));
    dock.hidden = !r?.station;
    if (dock.hidden) return;
    if (!same(shown, r.station) || shown.name !== r.station.name) { shown = r.station; dock.replaceChildren(avatar(shown), text, key); }
    dock.classList.toggle("bad", r.state === "error");
    text.firstChild.data = r.station.name;
    text.lastChild.textContent = doing(r) || r.title || "Spielt live";
    key.replaceChildren(icon(sounds(r) ? "pause" : "play"));
    key.setAttribute("aria-label", sounds(r) ? "Pause" : "Wiedergabe");
  });

  app.replaceChildren(h("main", { class: "radio" },
    h("div", { class: "head" }, h("a", { class: "round", href: "#/", "aria-label": "Zurück" }, icon("back")), h("h1", {}, "Internetradio")),
    h("div", { class: "find" }, icon("search"), input), off, body, dock));
  look();
}

// ---- settings: the pieces ----

const box = (...k) => (k.flat().some(Boolean) ? h("div", { class: "box" }, ...k) : null);
const hint = (t) => h("p", { class: "hint" }, t);
const title = (t) => h("h2", {}, t);
const label = (t, small) => h("span", { class: "l" }, t, small && h("small", {}, small));
const link = (t, to, value, small) => h("a", { class: "row", href: "#/settings/" + to }, label(t, small), value != null && h("span", { class: "v" }, value), icon("next"));
const info = (t, v) => h("div", { class: "row" }, label(t), h("span", { class: "v" }, v || "–"));
const button = (t, f, bad) => h("button", { class: "row " + (bad ? "bad" : "act"), onclick: f }, label(t));
function toggle(t, small, set) {
  const c = h("input", { type: "checkbox", class: "sw", role: "switch", onchange: async () => { if (!(await set(c.checked))) c.checked = !c.checked; } });
  const e = h("label", { class: "row" }, label(t, small), c);
  e.show = (v) => { if (v != null) c.checked = v; };
  return e;
}
function choice(t, small, items, set) {
  const s = h("select", { "aria-label": t, onchange: () => set(s.value) }, items.map(([v, n]) => h("option", { value: v }, n)));
  const e = h("label", { class: "row" }, label(t, small), s);
  e.show = (v) => { if (v != null && document.activeElement !== s) s.value = v; };
  return e;
}
function range(t, small, props, send, text) {
  const v = h("span", { class: "v" }), r = slider({ "aria-label": t, ...props }, send, (n) => { v.textContent = text ? text(n) : n; });
  const e = h("div", { class: "row col" }, h("div", { class: "row", style: null }, label(t, small), v), r);
  e.firstChild.className = "lr";
  e.show = r.show;
  return e;
}
/** The PIC's own settings, kept and shown by it: a control bound to `panel`'s key. */
const bound = (key, e, map = (x) => x) => { watch((s) => { const v = s.panel?.[key]; if (v != null) e.show(map(v)); }); return e; };
const isOn = (v) => v === "on";
const svc = (key, t, small) => { const e = toggle(t, small, (v) => change(key, v ? "on" : "off")); e.show(cfg.settings[key] === "on"); return e; };
const panelSwitch = (key, t, small) => bound(key, toggle(t, small, (v) => act(key, v ? "on" : "off")), isOn);
function form(submit, text, ...fields) {
  const err = h("p", { class: "err", hidden: true, role: "alert" }), go = h("button", { class: "btn", type: "submit" }, text);
  return h("form", { class: "box pad", onsubmit: async (e) => {
    e.preventDefault();
    err.hidden = true;
    go.disabled = true;
    try { await submit(); } catch (x) { err.textContent = x.message; err.hidden = false; }
    go.disabled = false;
  } }, ...fields, err, go);
}
async function send(key, value) { await api("set", { key, value }); await load(); }

// ---- settings: the pages ----

const WIFI = { off: "Aus", scanning: "Sucht das Netz", connecting: "Verbindet", connected: "Verbunden", wrongkey: "Passwort falsch", notfound: "Nicht in Reichweite", failed: "Verbindung abgelehnt", idle: "Nicht eingerichtet" };
const wifiState = (s) => WIFI[String(s || "").replace(/_/g, "").toLowerCase()] || "–";
const bars = (dbm) => (!dbm ? "" : dbm <= 60 ? "Sehr gut" : dbm <= 70 ? "Gut" : dbm <= 78 ? "Schwach" : "Sehr schwach");
const LANG = [["de", "Deutsch"], ["en", "English"], ["fr", "Français"], ["es", "Español"], ["it", "Italiano"], ["nl", "Nederlands"], ["sv", "Svenska"], ["ru", "Русский"], ["zh", "中文"], ["ja", "日本語"]];
const LOGNAMES = { "zd1-linkd": "Bedienteil", airplay: "AirPlay", spotify: "Spotify", radio: "Internetradio", bluetooth: "Bluetooth", snapcast: "Snapcast", wifi: "WLAN", ethernet: "LAN", time: "Uhrzeit", web: "Diese Seite", ssh: "SSH", confirm: "Prüfung nach dem Start" };
const ip4 = (s) => /^(\d{1,3}\.){3}\d{1,3}$/.test(s) && s.split(".").every((x) => +x < 256);

const TOP = [["sound", "Klang und Lautstärke"], ["services", "Musikdienste"], ["network", "Netzwerk"], ["display", "Anzeige und Uhr"], ["power", "Energie"], ["security", "Sicherheit"], ["system", "System"]];

const PAGES = {
  sound: ["Klang und Lautstärke", () => [
    box(bound("max", range("Maximale Lautstärke", "Lauter geht es auch über AirPlay und die Tasten nicht", { min: 10, max: 99 }, (v) => act("max", v)), Number)),
    title("Beim Einschalten"),
    (() => {
      const r = range("Startlautstärke", null, { min: 0, max: 99 }, (v) => act("start", v));
      const t = toggle("Feste Startlautstärke", "Sonst gilt die zuletzt eingestellte", (v) => { r.hidden = !v; return act("start", v ? 30 : 100); });
      watch((s) => { const v = s.panel?.start; if (v != null) { t.show(+v < 100); r.hidden = +v >= 100; if (+v < 100) r.show(+v); } });
      return box(t, r);
    })(),
  ]],
  services: ["Musikdienste", () => [
    box(...["airplay", "spotify", "radio", "bluetooth", "snapcast"].map((k) => link(PLAYERS[k], "services/" + k, cfg.settings[k] === "on" ? "An" : "Aus"))),
    hint("Nicht genutzte Dienste kannst du ausschalten. Das spart Speicher."),
  ]],
  "services/airplay": ["AirPlay", () => {
    const pin = field("PIN, vier Ziffern", { inputmode: "numeric", maxlength: 4, value: cfg.settings["airplay.pin"] || "", placeholder: "Keine PIN" });
    return [
      box(svc("airplay", "AirPlay", "Von iPhone, iPad, Mac und Apple TV")),
      title("Zugang"),
      form(async () => {
        if (pin.input.value && !/^\d{4}$/.test(pin.input.value)) throw new Error("Die PIN braucht genau vier Ziffern.");
        await send("airplay.pin", pin.input.value); toast("Gespeichert");
      }, "PIN speichern", pin),
      hint("Mit PIN fragt ein neues Gerät einmal danach und bleibt dann gekoppelt. Ohne PIN darf jeder im Netz abspielen."),
      box(info("Gekoppelte Geräte", String(cfg.pairings)), cfg.pairings > 0 && button("Kopplungen löschen", async () => {
        if (await ask("Kopplungen löschen?", "Alle Geräte müssen sich danach neu koppeln.", "Löschen", true) && await change("airplay.forget", "yes", "Kopplungen gelöscht")) route();
      }, true)),
    ];
  }],
  "services/spotify": ["Spotify", () => {
    const q = choice("Qualität", null, [["96", "Normal, 96 kbit/s"], ["160", "Hoch, 160 kbit/s"], ["320", "Sehr hoch, 320 kbit/s"]], (v) => change("spotify.bitrate", v));
    q.show(cfg.settings["spotify.bitrate"]);
    return [box(svc("spotify", "Spotify Connect", "Braucht Spotify Premium"), q), hint("In der Spotify-App erscheint der Lautsprecher unter den verfügbaren Geräten."), hint("Springt die Wiedergabe sofort auf Pause? Dann verweigert Spotify deinem Konto die Wiedergabe auf diesem Lautsprecher. Wähle ihn in der Spotify-App stattdessen über AirPlay aus und schalte Spotify Connect hier ab.")];
  }],
  "services/radio": ["Internetradio", () => [
    box(svc("radio", "Internetradio", "Sender mit MP3 oder AAC"), h("a", { class: "row", href: "#/radio" }, label("Sender suchen und ordnen"), icon("next"))),
    hint("Die Quellentaste am Lautsprecher schaltet auch durch die drei Sender, die du auf ihre Plätze legst. Dafür muss das Handy nicht an sein."),
    hint("Reißt die Verbindung zu einem Sender ab, spielt der Lautsprecher weiter, was er schon geladen hat, und verbindet sich selbst neu."),
  ]],
  "services/bluetooth": ["Bluetooth", () => {
    const state = h("span", { class: "v" }), phones = h("span", { class: "v" });
    let s = {}, src;
    const say = (v, text) => run("do", { key: "bluetooth", value: v }, text);
    // the stick has no power while the speaker is on AirPlay's source
    const pair = button("Neues Gerät koppeln", async () => {
      if (s.pairing === "on") return say("pairing-off");
      if (src !== "bluetooth" && !(await act("source", "bluetooth"))) return;
      if (await say("pairing-on")) toast("Wähle den Lautsprecher jetzt am Handy unter Bluetooth aus");
    });
    const join = button("Verbinden", () => say(s.peer ? "disconnect" : "connect"));
    const forget = button("Kopplungen löschen", async () => {
      if (await ask("Kopplungen löschen?", "Alle Handys müssen sich danach neu koppeln.", "Löschen", true)) say("forget", "Kopplungen gelöscht");
    }, true);
    watch((v) => {
      const on = !!v.bluetooth;
      s = v.bluetooth || {};
      src = v.panel?.source;
      const stick = s.adapter === "on";
      state.textContent = !on ? "Aus" : !stick ? (src === "bluetooth" ? "Kein Stick gefunden" : "Wartet auf die Quelle Bluetooth") : s.peer ? "Verbunden mit " + s.peer : s.pairing === "on" ? "Bereit zum Koppeln" : "Bereit";
      phones.textContent = s.phones || "–";
      pair.hidden = !on;
      pair.firstChild.textContent = s.pairing === "on" ? "Koppeln beenden" : "Neues Gerät koppeln";
      join.hidden = !stick || !(+s.phones || s.peer);
      join.firstChild.textContent = s.peer ? "Trennen" : "Letztes Handy verbinden";
      forget.hidden = !stick || !+s.phones;
    });
    return [
      box(svc("bluetooth", "Bluetooth", "Braucht einen Bluetooth-Stick in der USB-Buchse"), h("div", { class: "row" }, label("Status"), state), h("div", { class: "row" }, label("Gekoppelte Handys"), phones)),
      box(pair, join, forget),
      hint("Während AirPlay, Spotify oder Snapcast den Lautsprecher haben, bekommt der Stick keinen Strom. Etwa eine Minute nach dem Ende der Musik ist Bluetooth wieder erreichbar, mit der Quelle Bluetooth sofort. Aus dem Standby weckt ein Handy den Lautsprecher nicht über Bluetooth."),
    ];
  }],
  "services/snapcast": ["Snapcast", () => {
    const srv = field("Server", { value: cfg.settings["snapcast.server"] || "", placeholder: "Automatisch finden" });
    const lat = field("Verzögerung in Millisekunden", { inputmode: "numeric", value: cfg.settings["snapcast.latency"] || "0" });
    const found = h("div");
    const look = async () => {
      found.replaceChildren(hint("Suche läuft …"));
      try {
        await api("servers"); await wait(2200);
        const l = await api("servers");
        found.replaceChildren(l.length ? box(l.map((s) => button(`${s.name} (${s.host})`, () => { srv.input.value = s.port === 1704 ? s.host : `${s.host}:${s.port}`; }))) : hint("Kein Snapcast-Server gefunden."));
      } catch (e) { found.replaceChildren(hint(e.message)); }
    };
    return [
      box(svc("snapcast", "Snapcast", "Mehrere Räume im Gleichklang")), title("Verbindung"),
      form(async () => {
        if (!/^\d{1,5}$/.test(lat.input.value) || +lat.input.value > 65535) throw new Error("Die Verzögerung ist eine Zahl von 0 bis 65535.");
        await send("snapcast.server", srv.input.value.trim()); await send("snapcast.latency", lat.input.value); toast("Gespeichert");
      }, "Speichern", srv, lat),
      box(button("Server im Netz suchen", look)), found,
    ];
  }],
  network: ["Netzwerk", () => {
    const i = cfg.info;
    return [
      box(link("WLAN", "network/wifi", i.wifi_ssid || wifiState(i.wifi)), link("LAN-Kabel", "network/eth", i.eth_link ? i.eth_ip || "Verbunden" : "Kein Kabel")),
      title("Erreichbar unter"), box(info("Name", "http://" + i.host), i.wifi_ip && info("WLAN-Adresse", i.wifi_ip), i.eth_link && info("LAN-Adresse", i.eth_ip), info("MAC-Adresse", i.mac)),
      hint("Zieht der Lautsprecher um, stecke ihn per LAN-Kabel an den neuen Router. Diese Seite öffnet sich dann auf jedem Handy im selben Netz, und du kannst hier das WLAN wählen."),
    ];
  }],
  "network/wifi": ["WLAN", (page) => {
    const state = h("span", { class: "v" }), list = h("div", {}, hint("Suche Netze …"));
    const upd = () => { const i = cfg.info; state.textContent = [i.wifi_ssid, wifiState(i.wifi), i.wifi === "connected" && bars(i.signal)].filter(Boolean).join(", "); };
    upd();
    (async () => {
      let first = true;
      while (page.isConnected || first) {
        try {
          const l = await api("scan");
          if (first) await wait(2500);
          const known = new Set(cfg.networks.map((n) => n.ssid));
          const nets = (first ? await api("scan") : l).filter((n) => !known.has(n.ssid));
          list.replaceChildren(nets.length ? box(nets.map((n) => {
            const can = n.security === "open" || n.security === "psk";
            const e = h("button", { class: "row", disabled: !can, onclick: () => join(n.ssid, n.security === "open") }, label(n.ssid, can ? null : "Diese Verschlüsselung kann der Lautsprecher nicht"), h("span", { class: "v" }, bars(n.signal)), n.security !== "open" && icon("lock"));
            return e;
          })) : hint("Keine weiteren Netze gefunden."));
          first = false;
          await load(); upd();
        } catch (e) { list.replaceChildren(hint(e.message)); if (e.cancelled) return; first = false; }
        await wait(6000);
      }
    })();
    const on = toggle("WLAN", null, (v) => address("wifi", { mode: v ? "dhcp" : "off" }));
    on.show(cfg.settings["wifi.mode"] !== "off");
    return [
      box(on, h("div", { class: "row" }, label("Status"), state), link("Adresse", "network/wifi/address", cfg.settings["wifi.mode"] === "static" ? "Fest" : "Automatisch")),
      cfg.networks.length > 0 && title("Bekannte Netze"),
      cfg.networks.length > 0 && box(cfg.networks.map((n, i) => link(n.ssid, "network/wifi/known/" + encodeURIComponent(n.ssid), i === 0 && cfg.networks.length > 1 ? "Bevorzugt" : null))),
      title("In Reichweite"), list,
      box(button("Verstecktes Netz eingeben", () => join("", false))),
    ];
  }],
  "network/wifi/address": ["WLAN-Adresse", () => addressForm("wifi")],
  "network/eth": ["LAN-Kabel", () => {
    const i = cfg.info;
    return [box(info("Status", i.eth_link ? "Verbunden" : "Kein Kabel"), i.eth_link && info("Adresse", i.eth_ip)), title("Adresse"), ...addressForm("eth")];
  }],
  display: ["Anzeige und Uhr", () => {
    const b = bound("brightness", range("Helligkeit des Displays", null, { min: 0, max: 3 }, (v) => act("brightness", v), (v) => v + 1 + " von 4"), Number);
    const t = choice("Farben dieser Seite", "Gilt nur auf diesem Gerät", [["auto", "Wie das System"], ["light", "Hell"], ["dark", "Dunkel"]], (v) => { localStorage.setItem("theme", v); look(); });
    t.show(localStorage.getItem("theme") || "auto");
    return [box(b, bound("language", choice("Sprache am Gerät", null, LANG, (v) => act("language", v))), link("Uhr", "display/clock")), title("Weboberfläche"), box(t)];
  }],
  "display/clock": ["Uhr", () => {
    const zones = Array.from({ length: 25 }, (_, i) => i - 12).map((z) => [String(z), `UTC${z < 0 ? "−" : "+"}${Math.abs(z)}`]);
    const time = h("input", { type: "time", "aria-label": "Uhrzeit" });
    const manual = h("div", { class: "box pad" }, h("label", { class: "field" }, h("span", {}, "Uhrzeit"), time), h("button", { class: "btn", onclick: async () => { if (time.value && await act("clock", time.value)) toast("Uhr gestellt"); } }, "Uhr stellen"));
    const auto = toggle("Automatisch stellen", "Aus dem Internet", (v) => { manual.hidden = v; return v ? act("clock", "auto") : true; });
    watch((s) => { const c = s.panel?.clock; if (c && !manual.contains(document.activeElement)) { auto.show(c === "auto"); manual.hidden = c === "auto"; } });
    return [box(auto, bound("zone", choice("Zeitzone", "Deutschland: UTC+1", zones, (v) => act("zone", v))), panelSwitch("summer", "Sommerzeit", "Stellt eine Stunde vor")), manual];
  }],
  power: ["Energie", () => [
    box(panelSwitch("autostandby", "Automatisch ausschalten", "Nach einiger Zeit ohne Musik"),
      bound("netstandby", toggle("Netzwerk-Standby", "Im Standby über das Netz erreichbar", async (v) => {
        if (!v && !(await ask("Netzwerk-Standby ausschalten?", "Ausgeschaltet ist der Lautsprecher dann weder für AirPlay noch für diese Seite erreichbar. Einschalten geht nur noch am Gerät.", "Ausschalten"))) return false;
        return act("netstandby", v ? "on" : "off");
      }), isOn)),
    hint("Ohne Netzwerk-Standby verbraucht der Lautsprecher ausgeschaltet am wenigsten."),
  ]],
  security: ["Sicherheit", () => {
    const p = choice("Passwort verlangen", null, [["settings", "Für Einstellungen"], ["all", "Für alles"], ["off", "Nie"]], async (v) => {
      if (v === "off" && !(await ask("Schutz ausschalten?", "Dann kann jeder in deinem Netz die Einstellungen ändern.", "Ausschalten", true))) return p.show(cfg.protect);
      document.activeElement.blur();
      if (await run("protect", { protect: v }, "Gespeichert")) { cfg.protect = v; hello = await raw("hello"); }
      p.show(cfg.protect);
    });
    p.show(cfg.protect);
    return [
      cfg.password_delivered && h("div", { class: "note" }, h("span", {}, "Es gilt noch das Werkspasswort „denon“."), h("a", { href: "#/settings/security/password" }, "Ändern")),
      cfg.password_delivered && h("p", { class: "hint" }),
      box(p, link("Passwort ändern", "security/password")),
      hint("Dasselbe Passwort gilt für SSH, Benutzer root."),
      box(hello.session && button("Hier abmelden", async () => { if (await run("logout", {}, "Abgemeldet")) { hello = await raw("hello"); location.hash = "#/"; } }),
        button("Alle Geräte abmelden", async () => { if (await run("logout-all", {}, "Alle abgemeldet")) { hello = await raw("hello"); location.hash = "#/"; } }, true)),
      title("Passwort vergessen"),
      hint("Drücke beim Einschalten lauter und leiser zugleich. Das setzt den ganzen Lautsprecher zurück. Willst du nur das Passwort zurücksetzen, wähle in der Anmeldung „Passwort vergessen“ und drücke am Gerät Play/Pause."),
    ];
  }],
  "security/password": ["Passwort ändern", () => {
    const [old, a, b] = [["Bisheriges Passwort", "current-password"], ["Neues Passwort", "new-password"], ["Neues Passwort wiederholen", "new-password"]].map(([t, c]) => field(t, { type: "password", autocomplete: c }));
    return [form(async () => {
      if (a.input.value.length < 4) throw new Error("Das neue Passwort braucht mindestens vier Zeichen.");
      if (a.input.value !== b.input.value) throw new Error("Die neuen Passwörter sind verschieden.");
      await raw("password", { ...(await prove(old.input.value)), hash: crypt(a.input.value, newSetting()) });
      hello = await raw("hello"); toast("Passwort geändert"); location.hash = "#/settings/security";
    }, "Passwort ändern", old, a, b), hint("Alle anderen Geräte werden abgemeldet. Ab Werk lautet das Passwort „denon“.")];
  }],
  system: ["System", () => [
    failedNote(),
    box(link("Name", "system/name", cfg.settings.name), link("Update", "system/update", cfg.system.running === "rescue" ? "Grundsystem" : version(cfg.system.running)), link("Über den Lautsprecher", "system/about"), link("Protokolle", "system/logs", null, "Für die Fehlersuche")),
    box(button("Neu starten", async () => { if (await ask("Neu starten?", "Die Wiedergabe stoppt. Nach etwa einer Minute ist der Lautsprecher wieder da.", "Neu starten") && await run("restart", {}, "Startet neu")) location.hash = "#/"; }), link("Zurücksetzen", "system/reset")),
  ]],
  "system/update": ["Update", () => {
    const s = cfg.system, other = s.running === "a" ? "b" : s.running === "b" ? "a" : null;
    const file = h("input", { type: "file", hidden: true, onchange: () => { if (file.files[0]) update(file.files[0]); file.value = ""; } });
    const back = (slot, t, text) => button(t, async () => { if (await ask(t + "?", text, "Neu starten") && await run("start", { slot })) restarting(slot); });
    const kept = s.running === "rescue" ? [s.good].filter(Boolean) : [other].filter((x) => s[x]);
    return [
      failedNote(),
      box(info("Läuft jetzt", s.running === "rescue" ? "Grundsystem" : version(s.running)), s.running !== "rescue" && info("Zustand", s.trial ? "Wird geprüft" : "In Ordnung")),
      box(button("Update-Datei wählen", () => file.click())), file,
      hint("Die neue Version kommt neben die bisherige. Startet sie nicht richtig, läuft danach von selbst wieder die bisherige."),
      (kept.length > 0 || other) && title("Andere Version starten"),
      box(kept.map((x) => back(x, `Version ${s[x]} starten`, "Die Wiedergabe stoppt. Der Lautsprecher prüft die Version nach dem Start.")),
        other && back("rescue", "Grundsystem starten", "Das Grundsystem ist die fest eingebaute Version. Beim nächsten Einschalten läuft wieder die normale.")),
      hint("Reagiert der Lautsprecher nach einem Update nicht mehr: Netzstecker viermal ziehen und einstecken, dazwischen jeweils 30 Sekunden warten. Beim vierten Mal startet das Grundsystem."),
    ];
  }],
  "system/name": ["Name", () => {
    const n = field("Name des Lautsprechers", { value: cfg.settings.name, maxlength: 40 });
    return [form(async () => { await send("name", n.input.value.trim()); toast("Gespeichert"); history.back(); }, "Speichern", n), hint("So erscheint er in AirPlay, Spotify und auf dem Display. Leer gilt wieder der Name ab Werk. Laufende Musik stoppt kurz.")];
  }],
  "system/about": ["Über den Lautsprecher", () => {
    const i = cfg.info, m = Math.floor((i.uptime || 0) / 60);
    return [box(info("Modell", "Denon DSD-501"), info("Firmware", i.os), info("Startabbild", i.boot), info("Läuft seit", m < 60 ? m + " min" : m < 2880 ? Math.floor(m / 60) + " Stunden" : Math.floor(m / 1440) + " Tagen"), info("MAC-Adresse", i.mac), i.bssid && info("WLAN-Zugangspunkt", i.bssid))];
  }],
  "system/logs": ["Protokolle", () => [box(cfg.logs.map((l) => link(LOGNAMES[l] || l, "system/logs/" + l)))]],
  "system/reset": ["Zurücksetzen", () => {
    const reset = (what, t, text) => button(t, async () => { if (await ask(t + "?", text, "Zurücksetzen", true) && await run("reset", { what }, "Zurückgesetzt")) location.hash = "#/"; }, true);
    return [
      box(reset("settings", "Einstellungen zurücksetzen", "Lautstärkegrenzen, Dienste, Anzeige und Name gelten wieder wie ab Werk. WLAN, Kopplungen und Passwort bleiben.")),
      hint("WLAN, gekoppelte Geräte und Passwort bleiben erhalten."),
      box(reset("all", "Auf Werkszustand setzen", "Alles wird gelöscht, auch WLAN und Passwort. Über WLAN ist der Lautsprecher danach nicht mehr erreichbar, du brauchst ein LAN-Kabel zum Einrichten.")),
      hint("Löscht auch WLAN, Kopplungen und Passwort. Am Gerät geht das mit lauter und leiser zugleich beim Einschalten."),
    ];
  }],
};
const version = (slot) => cfg.system[slot] || "?";
/** Why what was to start doesn't run, as zd1-slot has it: "SLOT WHY". */
const FAILED = {
  start: "Sie ist nicht bis zum Ende gestartet.", unreadable: "Sie ließ sich nicht lesen.", empty: "Sie war nicht mehr da.",
  stuck: "Sie wurde mehrmals hintereinander gestartet, ohne fertig zu werden.", network: "Sie kam nicht ins Netz.",
  web: "Diese Seite lief dort nicht.", ssh: "Der Fernzugang lief dort nicht.", display: "Sie erreichte Display und Tasten nicht.",
};
const failedText = () => { const [slot, why] = cfg.system.failed.split(" "); return `Die Version ${version(slot)} läuft nicht. ${FAILED[why] || ""}`; };
const failedNote = () => cfg.system.failed && h("div", { class: "note", role: "status" }, h("span", {}, failedText()));

/** Sends an update file; the speaker writes it as it comes, so what is sent is written. */
async function update(file) {
  const m = /^DSD501-SYSTEM \d+ (\S+) /.exec(await file.slice(0, 200).text());
  if (!m) return toast("Das ist keine Update-Datei für diesen Lautsprecher.");
  if (!(await ask(`Version ${m[1]} einspielen?`, "Das dauert einige Minuten. Die Wiedergabe stoppt, danach startet der Lautsprecher neu. Lass ihn so lange am Strom und diese Seite offen.", "Einspielen"))) return;
  try { await api("settings"); } catch (e) { return toast(e.message); } // the password, before the file is on its way
  dialog((close) => {
    const text = h("p", {}, "Speicher wird vorbereitet …"), bar = h("progress", { max: 100, "aria-label": "Fortschritt" });
    const x = new XMLHttpRequest();
    x.open("POST", "/api/update");
    x.setRequestHeader("X-Denon", "1");
    x.upload.onprogress = (e) => { const p = Math.floor((e.loaded / e.total) * 100); if (p > 5) { bar.value = p; text.textContent = p < 100 ? `Wird eingespielt: ${p} %` : "Wird geprüft …"; } };
    const failed = (t) => { close(); dialog((c) => [h("h1", {}, "Nicht eingespielt"), h("p", {}, t), h("button", { class: "btn", onclick: () => { c(); route(); } }, "Schließen")]); };
    x.onload = () => {
      let r = {};
      try { r = JSON.parse(x.responseText); } catch { /* no answer of ours */ }
      if (x.status === 200) { close(); restarting(null, r.version); } else failed(r.error || "Fehler " + x.status);
    };
    x.onerror = () => failed("Die Verbindung zum Lautsprecher ist abgerissen. Es läuft weiter die bisherige Version.");
    x.send(file);
    return [h("h1", {}, "Update " + m[1]), text, bar];
  });
}
/** Follows a restart into another version, until it is the one that stays or the one before is back. */
function restarting(slot, name) {
  dialog((close) => {
    const text = h("p", {}, "Der Lautsprecher startet neu. Das dauert etwa eine Minute."), bar = h("progress", { "aria-label": "Bitte warten" });
    const done = h("button", { class: "btn", hidden: true, onclick: () => { close(); route(); } }, "Fertig");
    const end = (t) => { text.textContent = t; bar.remove(); done.hidden = false; };
    (async () => {
      const before = cfg.info.uptime || 0, t0 = Date.now();
      await wait(5000);
      while (Date.now() - t0 < 8 * 60000) {
        await wait(3000);
        const c = await Promise.race([raw("settings").catch(() => null), wait(8000)]);
        if (!c || (c.info.uptime > before + 5 && Date.now() - t0 < 60000)) continue; // away, or not yet
        cfg = c;
        const s = c.system;
        if (s.trial) { text.textContent = "Die Version ist gestartet und wird geprüft …"; continue; }
        if (slot === "rescue" && s.running === "rescue") return end("Das Grundsystem läuft.");
        if (s.failed) return end(`${failedText()} Es läuft wieder ${s.running === "rescue" ? "das Grundsystem" : "Version " + version(s.running)}.`);
        return end(`Version ${name || version(s.running)} läuft und ist geprüft.`);
      }
      end("Der Lautsprecher meldet sich nicht. Zieh den Netzstecker und steck ihn wieder ein. Hilft das nicht, hat er vielleicht eine neue Adresse bekommen.");
    })();
    return [h("h1", {}, "Neustart"), text, bar, done];
  });
}

/** Pages with a name in their address. */
function named(path) {
  let m = /^network\/wifi\/known\/(.+)$/.exec(path);
  if (m) {
    const ssid = decodeURIComponent(m[1]);
    return [ssid, () => [
      box(cfg.networks.length > 1 && button("Bevorzugen", async () => { if (await change("wifi.first", ssid)) history.back(); }), button("Passwort neu eingeben", () => join(ssid, false))),
      box(button("Netz vergessen", async () => {
        const last = cfg.networks.length === 1 ? "Es ist das einzige Netz: Ohne LAN-Kabel ist der Lautsprecher danach nicht mehr erreichbar." : "Der Lautsprecher verbindet sich nicht mehr damit.";
        if (await ask("Netz vergessen?", last, "Vergessen", true) && await change("wifi.forget", ssid)) history.back();
      }, true)),
    ]];
  }
  m = /^system\/logs\/([\w-]+)$/.exec(path);
  if (m) return [LOGNAMES[m[1]] || m[1], () => {
    const p = h("pre", {}, "Lädt …"), get = async () => { try { p.textContent = (await api("log/" + m[1])) || "Noch leer."; p.scrollTop = p.scrollHeight; } catch (e) { p.textContent = e.message; } };
    get();
    return [box(p), box(button("Aktualisieren", get))];
  }];
  return null;
}

async function join(ssid, open) {
  await dialog((close) => {
    const s = field("Name des Netzes", { value: ssid }), p = field("WLAN-Passwort", { type: "password", autocomplete: "off" });
    const show = h("label", { class: "row" }, label("Passwort zeigen"), h("input", { type: "checkbox", class: "sw", onchange: (e) => { p.input.type = e.target.checked ? "text" : "password"; } }));
    const f = form(async () => {
      const name = s.input.value, pw = p.input.value;
      if (!name || bytes(name).length > 32) throw new Error("Der Name des Netzes fehlt oder ist zu lang.");
      let key = "";
      if (!open && pw) {
        if (/^[0-9a-f]{64}$/i.test(pw)) key = pw.toLowerCase();
        else if (pw.length < 8 || pw.length > 63) throw new Error("Ein WLAN-Passwort hat 8 bis 63 Zeichen.");
        else { await wait(30); key = wpaKey(pw, name); }
      } else if (!open && ssid) throw new Error("Das WLAN-Passwort fehlt.");
      await api("set", { key: "wifi.add", value: key ? `wpa2 ${key} ${name}` : `open ${name}` });
      close(true);
      joining(name);
    }, "Verbinden", !ssid && s, !open && p, !open && show);
    f.classList.remove("box", "pad");
    f.append(h("button", { class: "btn alt", type: "button", onclick: () => close() }, "Abbrechen"));
    return [h("h1", {}, ssid || "Verstecktes Netz"), !ssid && hint("Ohne Passwort gilt das Netz als offen."), f, ].filter(Boolean);
  });
}
/** Follows a join until it stands or fails. The way to the speaker may go away with the old network. */
function joining(name) {
  return dialog((close) => {
    const text = h("p", {}, "Verbindet …");
    let open = true;
    (async () => {
      for (let i = 0; i < 30 && open; i++) {
        await wait(2000);
        try {
          const { info: n } = await raw("settings"), state = String(n.wifi).replace(/_/g, "");
          if (n.wifi_ssid === name && state === "connected" && n.wifi_ip) { text.textContent = `Verbunden. Die Adresse ist ${n.wifi_ip}.` + (n.eth_link ? " Das LAN-Kabel kannst du jetzt abziehen." : ""); return; }
          text.textContent = state === "connected" ? "Verbunden, wartet auf eine Adresse …" : ["wrongkey", "failed", "notfound"].includes(state) ? wifiState(state) + ". Es wird weiter versucht." : "Verbindet …";
        } catch { text.textContent = `Der Lautsprecher wechselt das Netz. Verbinde dein Handy mit „${name}“ und öffne http://${cfg.info.host}`; }
      }
    })();
    return [h("h1", {}, name), text, h("button", { class: "btn", onclick: () => { open = false; close(); route(); } }, "Fertig")];
  });
}

/** An address change, on trial: the speaker takes it back unless this page finds it again. */
async function address(iface, a) {
  const i = cfg.info, here = location.hostname === i[iface + "_ip"] || (location.hostname === i.host && !(iface === "wifi" && i.eth_link));
  if (a.mode === "off" && here && !(await ask("Ausschalten?", "Du bist gerade über diese Verbindung mit dem Lautsprecher verbunden. Er ist danach nur noch über den anderen Weg erreichbar.", "Ausschalten", true))) return false;
  const r = await api("address", { iface, address: "", gateway: "", dns: "", ...a });
  if (!here || a.mode === "off") {
    await wait(3000);
    try { await raw("keep", { token: r.token }); } catch { toast("Nicht bestätigt: Die alte Einstellung kommt in zwei Minuten zurück."); return false; }
    await load(); toast("Gespeichert");
    return true;
  }
  const to = `http://${a.mode === "static" ? a.address.split("/")[0] : i.host}/#/keep/${r.token}`;
  dialog(() => [h("h1", {}, "Neue Adresse"), h("p", {}, "Der Lautsprecher wechselt die Adresse. Diese Seite öffnet sich dort gleich neu. Klappt das nicht innerhalb von zwei Minuten, gilt wieder die alte."), h("a", { href: to }, "Jetzt öffnen")]);
  setTimeout(() => { location.href = to; }, 9000);
  return true;
}
function addressForm(iface) {
  const v = (k) => cfg.settings[`${iface}.${k}`] || "", i = cfg.info;
  const cur = i[iface + "_ip"] || "";
  const f = {
    address: field("Adresse mit Netzlänge", { value: v("address") || (cur && cur + "/24"), inputmode: "url" }),
    gateway: field("Router", { value: v("gateway") || cur.replace(/\d+$/, "1"), inputmode: "decimal" }),
    dns: field("Namensserver", { value: v("dns") || cur.replace(/\d+$/, "1"), inputmode: "decimal" }),
  };
  const fixed = h("div", {}, ...Object.values(f));
  let mode = v("mode") === "static" ? "static" : "dhcp";
  const seg = segments("Adresse", [["dhcp", "Automatisch"], ["static", "Fest"]], (m) => { mode = m; fixed.hidden = m !== "static"; });
  seg.show(mode);
  fixed.hidden = mode !== "static";
  return [form(async () => {
    if (mode === "dhcp") return void (await address(iface, { mode }));
    const a = Object.fromEntries(Object.entries(f).map(([k, e]) => [k, e.input.value.trim()])), [ip, len] = a.address.split("/");
    if (!ip4(ip) || !(+len >= 1 && +len <= 30)) throw new Error("Die Adresse braucht die Form 192.168.50.50/24.");
    if (![a.gateway, a.dns].every((x) => !x || ip4(x))) throw new Error("Router und Namensserver sind IPv4-Adressen.");
    await address(iface, { mode, ...a });
  }, "Übernehmen", h("div", { class: "field" }, seg), fixed), hint("Findet diese Seite den Lautsprecher unter der neuen Adresse nicht wieder, gilt nach zwei Minuten die alte.")];
}

// ---- where we are ----

async function settings(path) {
  try { await load(); } catch (e) {
    if (!e.cancelled) toast(e.message);
    location.hash = "#/";
    return;
  }
  const wide = matchMedia("(min-width: 820px)").matches, home = !path, at = path || (wide ? "sound" : "");
  const nav = h("nav", { "aria-label": "Einstellungen" },
    h("div", { class: "head" }, h("a", { class: "round", href: "#/", "aria-label": "Zurück zur Bedienung" }, icon("back")), h("h1", {}, "Einstellungen")),
    box(TOP.map(([k, t]) => { const a = link(t, k); if (at.split("/")[0] === k && wide) a.setAttribute("aria-current", "page"); return a; })));
  const main = h("main", { class: at.includes("/") ? "deep" : "" });
  app.replaceChildren(h("div", { class: "set" + (home ? " home" : "") }, nav, main));
  if (!at) return;
  const page = PAGES[at] || named(at);
  if (!page) { location.hash = "#/settings"; return; }
  const up = at.includes("/known/") || at.includes("/logs/") ? at.split("/").slice(0, -1).join("/").replace("/known", "") : at.split("/").slice(0, -1).join("/");
  main.append(h("div", { class: "head" }, h("a", { class: "round up", href: "#/settings" + (up && "/" + up), "aria-label": "Zurück" }, icon("back")), h("h1", {}, page[0])));
  main.append(...page[1](main).flat().filter(Boolean));
}

let turn = 0;
async function route() {
  const mine = ++turn, path = location.hash.replace(/^#\/?/, "");
  watchers = [];
  const keep = /^keep\/([0-9a-f]+)$/.exec(path);
  if (keep) {
    try { await raw("keep", { token: keep[1] }); toast("Neue Adresse übernommen"); } catch (e) { toast(e.message); }
    location.replace("#/");
    return;
  }
  if (!hello.operate) {
    app.replaceChildren(h("div", { class: "play" }, h("div", { class: "stage" }, cocoon()), h("button", { class: "btn", onclick: async () => { if (await login()) { listen(); route(); } } }, "Anmelden")));
    return;
  }
  if (path === "radio") { stations(); scrollTo(0, 0); return; }
  if (path === "settings" || path.startsWith("settings/")) { await settings(path.slice(9)); if (mine === turn) scrollTo(0, 0); } else operate();
}
addEventListener("hashchange", route);
(async () => {
  look();
  for (;;) { try { hello = await raw("hello"); break; } catch (e) { app.textContent = e.message; await wait(2000); } }
  if (hello.operate) listen();
  route();
})();
}
