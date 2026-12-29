# denon-radio: internet radio for the DSD-501

Plays MP3, AAC-LC and AAC+ stations over HTTP and HTTPS. Stations are found and kept on the speaker's page
(`denon-web`); the first three places are the speaker's own sources Preset 1-3, so its source key reaches them.

| File | |
|---|---|
| `src/net.rs` | opens an address: redirects, M3U / PLS, chunked, TLS, the titles in the stream (ICY) |
| `src/buffer.rs`, `src/frames.rs` | up to 30 s or 512 KB of what came; the MP3 / ADTS frames in it |
| `src/decode.rs` | samples (`module/codecs/mp3`, `module/codecs/aac`). AAC+: its AAC-LC core, brought to the full rate. The highest notes (above about 11 kHz) are missing; decoding them took 64-68 % of the CPU |
| `src/radio.rs` | the station that plays, the outages, the commands |
| `src/store.rs` | `/data/zd1/radio/stations.json`: at most 100 stations |
| `src/run.rs` | the output, the link, the socket |

`/run/denon-radio` takes a line of JSON (`{"do":"status"}`, `stations`, `play`, `pause`, `stop`, `next`, `prev`, `add`,
`remove`, `first`, `rename`, `preset`) and answers one; `watch` streams the status. From the shell:
`denon-radio --ask '{"do":"play","id":1}'`.

The search is the page's: the phone's browser asks radio-browser.info itself. The speaker asks it only for a kept
station whose address no longer works.

## What goes wrong and what comes of it

| | |
|---|---|
| the connection stalls or drops | what is buffered plays on; meanwhile again after 0.5 s, then twice as long each time, at most 15 s |
| the buffer runs dry | silence, and the speaker stays ours; it starts again once twice as much is there as before (2 s at first, at most 12 s) |
| the station sends too slowly | after 20 s as good as gone: a new connection |
| nothing for 15 min | over, with the reason on the page. A station that never played: 45 s |
| the station moved | its new address from radio-browser.info, by its id; the list keeps it |
| an address without sound we know (HLS, Ogg, a web page) | said so at once instead of trying on |
| damaged frames | dropped, the next whole one plays |
| the clock isn't set yet (TLS refuses) | tried again until it is; said so |
| denon-radio dies | `init` starts it, it plays on; three times, then it stays quiet |
| the station list is damaged | set aside as `stations.bad`, an empty one instead |
| radio-browser.info is gone | kept stations play all the same; the page tries its other servers, then offers the station's own address |
| another source or receiver takes the speaker | paused; the connection is closed, play begins live |

## Checked [2026-12-29]
- `cargo test -p denon-radio`: a station of our own that stalls, drops, redirects, sends rubbish, moves.
- 30 real stations on the host, 32-322 kbit/s: all play, 0.2-2.0 s to the first sound.
- On the unit, from RAM [HW]: 26-37 % CPU with TLS, about 3 MB; no xruns. A line cut: 11 s played on from the buffer,
  back 12 s after the station was. `kill -9`: plays on by itself.
- Preset 1-3 by command, from standby too; volume both ways; the source key itself; sound
  and display on a preset, seen and heard [HW]. **Not yet:** hours of playing.
