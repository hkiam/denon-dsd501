#!/usr/bin/env python3
"""Work on the running speaker without flashing: a program is replaced in RAM while the system runs. A reboot brings the
installed version back. Python's standard library only.

    dev.py HOST build                  the programs, cross-built (denon/docker/nix-build.sh; ~1 min)
    dev.py HOST push airplay|spotify|snapcast|web|bluetooth|radio|linkd ...   load the fresh build into RAM, restart the service with it
    dev.py HOST undo airplay|...       back to the flashed program
    dev.py HOST update FILE            a whole new system (dsd501-update.bin) into the slot not in use, and a restart: it runs
                                       on trial, and the one before comes back if it doesn't work
    dev.py HOST sh 'COMMAND'           a command on the speaker
    dev.py HOST log airplay|...        the end of the service's log

Not replaced by `push`: init (update) and the kernel (flash).

Over SSH (port 22, root) with the key the image lets in: ~/.ssh/dsd501_ed25519, or DSD501_KEY. The key's public half is
denon/ssh/authorized_keys.
"""

import hashlib
import os
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(REPO, "target/armv5te-unknown-linux-musleabi/module")
# service: (init's name for it, the program's link in the system)
SERVICES = {
    "airplay": ("airplay", "/usr/bin/zd1-airplay"),
    "spotify": ("spotify", "/usr/bin/zd1-spotify"),
    "snapcast": ("snapcast", "/usr/bin/zd1-snapcast"),
    # init starts linkd as `zd1 denon-linkd`, and looks for zd1 in /sbin first
    "bluetooth": ("bluetooth", "/usr/bin/denon-bt"),
    "radio": ("radio", "/usr/bin/denon-radio"),
    "web": ("web", "/usr/bin/denon-web"),
    "linkd": ("zd1-linkd", "/sbin/zd1"),
}
MULTICALL = "/usr/bin/zd1-dev"
IN_SLOT = "/tmp/zd1-dev"  # there / is read-only: mounted over the installed one
BTD = os.path.join(REPO, "emu/img/bt/btd")
KEEP_FREE_KB = 3000


KEY = os.environ.get("DSD501_KEY", os.path.expanduser("~/.ssh/dsd501_ed25519"))


def ssh(host, command, stdin=b"", timeout=60):
    """A command on the speaker; (its output and errors, its exit code)."""
    options = ["-i", KEY, "-o", "IdentitiesOnly=yes", "-o", "BatchMode=yes", "-o", "ConnectTimeout=20"]
    options += ["-o", "StrictHostKeyChecking=accept-new"]
    r = subprocess.run(
        ["ssh", *options, f"root@{host}", command],
        input=stdin,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        timeout=timeout,
    )
    if r.returncode == 255:
        raise SystemExit(f"dev.py: {r.stdout.decode('utf-8', 'replace').strip()}")
    return r.stdout, r.returncode


def sh(host, command, timeout=60):
    out, code = ssh(host, command, timeout=timeout)
    return out.decode("utf-8", "replace"), code


def must(host, command, timeout=60):
    out, code = sh(host, command, timeout)
    if code:
        raise SystemExit(f"dev.py: {command.splitlines()[0]}: exit {code}\n{out}")
    return out


def put(host, path, to):
    """One file to the speaker; its checksum must match before it takes the place of the old one."""
    data = open(path, "rb").read()
    free = int(must(host, "free | awk '/^Mem/ {print $4}'"))
    if free * 1024 < len(data) + KEEP_FREE_KB * 1024:
        raise SystemExit(f"dev.py: {free} KB free on the speaker, {len(data) // 1024} KB to load: undo something first")
    out, code = ssh(host, f"cat > {to}.new", data, 120)
    if code:
        raise SystemExit(f"dev.py: {to}.new: {out.decode('utf-8', 'replace')}")
    want = hashlib.sha256(data).hexdigest()
    if must(host, f"sha256sum {to}.new").split()[0] != want:
        must(host, f"rm -f {to}.new")
        raise SystemExit("dev.py: the file arrived damaged: nothing changed")
    must(host, f"chmod 755 {to}.new && mv {to}.new {to}")
    print(f"{os.path.basename(path)}: {len(data) // 1024} KB in RAM, {free} KB were free")


def state(host, service):
    lines = must(host, "zd1-ctl status").splitlines()
    return next((x for x in lines if x.split()[:1] == [service]), f"{service}: ?")


def from_slot(host):
    return not sh(host, "grep -q zd1.slot= /run/zd1/cmdline")[1]


def push_in_slot(host, names):
    """Every program is the one multicall there: it takes the installed one's place, who is restarted runs it."""
    must(host, f"umount -l /usr/bin/zd1 2>/dev/null; rm -f {IN_SLOT}")
    put(host, os.path.join(OUT, "zd1"), IN_SLOT)
    must(host, f"mount -o bind {IN_SLOT} /usr/bin/zd1")
    if "bluetooth" in names:
        must(host, "umount -l /usr/sbin/btd 2>/dev/null; rm -f /tmp/btd")
        put(host, BTD, "/tmp/btd")
        must(host, "mount -o bind /tmp/btd /usr/sbin/btd")
    for n in names:
        must(host, f"zd1-ctl restart {SERVICES[n][0]}")
    must(host, "sleep 4")
    for n in names:
        print(state(host, SERVICES[n][0]))


def undo_in_slot(host, names):
    must(host, f"umount -l /usr/bin/zd1 2>/dev/null; umount -l /usr/sbin/btd 2>/dev/null; rm -f {IN_SLOT} /tmp/btd")
    for n in names:
        must(host, f"zd1-ctl restart {SERVICES[n][0]}")
    print("back to the installed: " + " ".join(names) + " (the others with their next restart)")


def update(host, file):
    data = open(file, "rb").read()
    if not data.startswith(b"DSD501-SYSTEM "):
        raise SystemExit("dev.py: not an update file (emu/img/.../dsd501-update.bin)")
    receivers = "airplay spotify snapcast radio bluetooth"
    must(host, f"for s in {receivers}; do zd1-ctl stop $s; done >/dev/null 2>&1; true")
    print(f"{len(data) // 1024} KB, some minutes ...", flush=True)
    out, code = ssh(host, "zd1-slot update", data, 1200)
    print(out.decode("utf-8", "replace"), end="")
    if code:
        must(host, f"for s in {receivers}; do zd1-ctl start $s; done >/dev/null 2>&1; true")
        raise SystemExit("dev.py: not installed: nothing changed")
    sh(host, "sync; (sleep 1; kill -TERM 1) >/dev/null 2>&1 </dev/null &")
    print("it restarts into it, on trial; `sh 'zd1-slot plan'` in two minutes: good= is the slot, failed= says why not")


def push(host, names):
    if from_slot(host):
        return push_in_slot(host, names)
    if set(names) - {"linkd"}:
        put(host, os.path.join(OUT, "zd1"), MULTICALL)
    if "linkd" in names:
        put(host, os.path.join(OUT, "denon-linkd"), "/sbin/zd1")
        # the PIC had its ready from the one running (images before this file: not noted): a second one makes it start
        # over, and it hung there once [HW 2026-12-28]
        must(host, "touch /run/denon-pic-ready")
    for n in names:
        service, link = SERVICES[n]
        if n == "web" and sh(host, "zd1-ctl status | grep -q '^web'")[1]:
            # an image from before it: init doesn't know it, and zd1-netd has the port
            must(
                host,
                "zd1-ctl stop net; killall denon-web 2>/dev/null; sleep 1; "
                f"ln -sf {MULTICALL} {link}; setsid {link} >/var/log/web.log 2>&1 </dev/null &",
            )
            continue
        if n == "bluetooth":
            put(host, BTD, "/usr/sbin/btd")
            if sh(host, "zd1-ctl status | grep -q '^bluetooth'")[1]:
                # as above; ARGS: denon-bt's, e.g. a simulated phone's `--hci tcp:MAC:PORT` (bt_sim.py --serve)
                args = os.environ.get("ARGS", "")
                must(
                    host,
                    f"killall denon-bt 2>/dev/null; ln -sf {MULTICALL} {link}; "
                    f"setsid {link} {args} >/var/log/bluetooth.log 2>&1 </dev/null &",
                )
                continue
        if n == "radio" and sh(host, "zd1-ctl status | grep -q '^radio'")[1]:  # as above
            args = os.environ.get("ARGS", "")
            must(
                host,
                f"killall denon-radio 2>/dev/null; sleep 1; ln -sf {MULTICALL} {link}; "
                f"setsid {link} {args} >/var/log/radio.log 2>&1 </dev/null &",
            )
            continue
        if n != "linkd":
            # the first time, keep where the link pointed
            must(host, f"[ -L {link}.flashed ] || mv {link} {link}.flashed; ln -sf {MULTICALL} {link}")
        must(host, f"zd1-ctl restart {service}")
    must(host, "sleep 4")
    for n in names:
        print(state(host, SERVICES[n][0]))


def undo(host, names):
    if from_slot(host):
        return undo_in_slot(host, names)
    for n in names:
        service, link = SERVICES[n]
        if sh(host, f"zd1-ctl status | grep -q '^{service} '")[1]:
            # the flashed init doesn't know it: only ours is there
            must(host, f"killall {os.path.basename(link)} 2>/dev/null; sleep 1; rm -f {link}")
            continue
        must(host, f"rm -f {link}" if n == "linkd" else f"[ ! -L {link}.flashed ] || mv {link}.flashed {link}")
        must(host, f"zd1-ctl restart {service}")
    must(host, f"ls -l /usr/bin | grep -q -- '-> {MULTICALL}' || rm -f {MULTICALL}")
    print("back to the flashed: " + " ".join(names))


def main():
    a = sys.argv[1:]
    if len(a) < 2 or a[1] not in ("build", "push", "undo", "update", "sh", "log"):
        raise SystemExit(__doc__)
    host, what, rest = a[0], a[1], a[2:]
    if what in ("push", "undo", "log") and (not rest or set(rest) - set(SERVICES)):
        raise SystemExit("dev.py: which? " + " ".join(SERVICES))
    if what == "build":
        cargo = "cargo module -p zd1 --features denon && cargo module -p denon-linkd"
        btd = "nix build .#packages.aarch64-linux.btd -o /tmp/btd && mkdir -p emu/img/bt && cp -fL /tmp/btd/bin/btd emu/img/bt/"
        cmd = [os.path.join(REPO, "denon/docker/nix-build.sh")]
        cmd += [f"git config --global --add safe.directory '*'; nix develop .#cross --command sh -c '{cargo}' && {btd}"]
        sys.exit(subprocess.call(cmd))
    elif what == "push":
        push(host, rest)
    elif what == "update" and len(rest) == 1:
        update(host, rest[0])
    elif what == "undo":
        undo(host, rest)
    elif what == "sh":
        out, code = sh(host, " ".join(rest))
        print(out, end="")
        sys.exit(code)
    elif what == "log":
        print(must(host, f"tail -n 40 /var/log/{SERVICES[rest[0]][0]}.log"), end="")


if __name__ == "__main__":
    main()
