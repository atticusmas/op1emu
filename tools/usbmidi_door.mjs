#!/usr/bin/env node
// usbmidi_door.mjs: open-field's door in the EMULATED unit, over op1emu's USB MIDI socket (--usb-midi-socket PATH). It
// uses the install page's own door client (install-page/builder/door.mjs), as scripts/save_logs.mjs and unit_packs.mjs
// do, and never opens a MIDI port: only the socket. For tests of the emulator, never for the unit. The client is
// $OP1EMU_DOOR when set, else ../../install-page/builder/door.mjs, else ../../builder/door.mjs (an open-field checkout).
//
//   node tools/usbmidi_door.mjs SOCKET hello                 the door's hello (and the identity request's answer)
//   node tools/usbmidi_door.mjs SOCKET list                  the files of user/pk with their SHA-256
//   node tools/usbmidi_door.mjs SOCKET install FILE [NAME]   the page's whole change: FILE sent as NAME (default its own
//                                                            name), checked, commit 01; the unit asks on its screen (T1
//                                                            must be pressed in the emulator: an input script's
//                                                            when "the confirm page is asked for" +1500 press 6), applies,
//                                                            restarts; then hello again and the check after the restart
//   node tools/usbmidi_door.mjs SOCKET restart               a commit with no payload: the door restarts the unit, nothing
//                                                            applied (the page never sends it: checkMessage refuses it)
//   node tools/usbmidi_door.mjs SOCKET soak SECONDS [N]      hello, list and hash of every pack again and again, counting
//                                                            answers and faults; across restarts too, and with N a
//                                                            restart asked (commit, no payload) after every N rounds
import { existsSync, readFileSync } from "node:fs";
import { createHash } from "node:crypto";
import { basename, dirname, join } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import net from "node:net";

const HERE = dirname(fileURLToPath(import.meta.url));
const DOOR = process.env.OP1EMU_DOOR ||
  [join(HERE, "..", "..", "install-page", "builder", "door.mjs"), join(HERE, "..", "..", "builder", "door.mjs")].find((p) => existsSync(p));
if (!DOOR || !existsSync(DOOR)) {
  console.log("no door client at " + (DOOR || "../../install-page/builder/door.mjs or ../../builder/door.mjs") + ": set OP1EMU_DOOR to open-field's builder/door.mjs");
  process.exit(2);
}
const D = await import(pathToFileURL(DOOR).href);
const [sockPath, cmd, ...rest] = process.argv.slice(2);
if (!sockPath || !cmd) { console.log("usage: node usbmidi_door.mjs SOCKET hello|list|install FILE [NAME]|restart|soak SECONDS"); process.exit(2); }
const t0 = performance.now();
const say = (s) => console.log(((performance.now() - t0) / 1000).toFixed(2).padStart(7) + " s  " + s);

// ---------------------------------------------------------------- the socket as a MIDI port (raw MIDI bytes both ways)
function connectOnce(path) {
  return new Promise((ok, no) => {
    const sock = /^tcp:\d+$/.test(path) ? net.connect(Number(path.slice(4)), "127.0.0.1") : net.createConnection({ path });
    sock.once("connect", () => ok(sock));
    sock.once("error", no);
  });
}
async function connect(path, waitMs = 0) {
  const until = performance.now() + waitMs;
  for (;;) {
    try { return await connectOnce(path); }
    catch (e) { if (performance.now() > until) throw e; await new Promise((r) => setTimeout(r, 200)); }
  }
}
function midiStream(sock, onMessage) {
  let msg = null, running = 0, need = 0, sysex = null;
  const lengthOf = (s) => (s & 0xf0) === 0xc0 || (s & 0xf0) === 0xd0 || s === 0xf1 || s === 0xf3 ? 1 : s === 0xf6 ? 0 : 2;
  sock.on("data", (buf) => {
    for (const x of buf) {
      if (x >= 0xf8) { if (x !== 0xf8 && x !== 0xfe) onMessage([x]); continue; }
      if (sysex) {
        if (x < 0x80) { sysex.push(x); continue; }
        if (x === 0xf7) { sysex.push(x); onMessage(sysex); sysex = null; continue; }
        sysex = null;
      }
      if (x === 0xf0) { sysex = [x]; running = 0; msg = null; continue; }
      if (x >= 0x80) { msg = [x]; need = lengthOf(x); running = x < 0xf0 ? x : 0; if (!need) { onMessage(msg); msg = null; } continue; }
      if (!msg) { if (!running) continue; msg = [running]; need = lengthOf(running); }
      msg.push(x);
      if (msg.length === need + 1) { onMessage(msg); msg = null; }
    }
  });
}

// one link: the socket, a DoorClient on it. A restart closes the socket (the unit's USB goes away); open() again.
const clock = { now: () => performance.now(), setTimer: (fn, ms) => setTimeout(fn, ms), clearTimer: (h) => clearTimeout(h) };
let sock = null, gone = true;
const queue = new D.MessageQueue(clock);
const others = [];
async function open(waitMs) {
  sock = await connect(sockPath, waitMs);
  gone = false;
  sock.on("close", () => { gone = true; queue.abort(); });
  sock.on("error", () => {});
  midiStream(sock, (m) => { if (m[0] === 0xf0) queue.push(m); if (!(m[0] === 0xf0 && m[1] === 0x7d)) others.push(m); });
}
let client = null;
const io = {
  send(bytes) {
    if (gone) throw new D.DoorError("silent", "the socket is closed (the unit restarts?)");
    const why = D.checkMessage(bytes, client.context());
    if (why) throw new Error("message refused: " + why);
    sock.write(Buffer.from(bytes));
  },
  next: (ms) => queue.next(ms), now: () => performance.now(), sleep: (ms) => new Promise((r) => setTimeout(r, ms)),
  stopped: () => false, release: () => { try { sock.destroy(); } catch {} gone = true; }, letGo: () => {},
};
client = new D.DoorClient(io, { onFault: (f) => say("door: " + f.text) });

async function hello() {
  const r = await client.connect();
  if (r.kind !== "door") throw new Error("connect: " + r.kind);
  const h = client.hello;
  say("hello: base " + h.baseVersion + " (" + h.release + "), door build " + h.build + ", protocol " + client.protocol + ", firmware " +
      D.firmwareOf(h.osId) + ", loader N" + (h.loaderSaid ? h.loaderGeneration : 1) + ", largest message " + client.limits.maxMessage);
  return h;
}
async function list() {
  const l = await client.listPacks(0, false, client.canHeader());
  const out = [];
  for (const e of l.entries) {
    const hh = e.isPack && !e.sizeUnknown && !e.nameCut ? await client.hashPack(e.name) : null;
    out.push({ name: e.name, size: e.size, sha256: hh ? hh.sha256 : null, version: e.headerRead ? e.version : null });
  }
  return out;
}
// the unit's USB goes away when it restarts and comes back with the new start (the emulator's new process makes its
// socket again): until then the old one may still answer the connect, or refuse it. Connect, hello, and again.
async function waitBack() {
  say("the unit restarts: waiting for its USB MIDI to come back");
  const until = performance.now() + 240000;
  for (;;) {
    client.resume();
    queue.clear();
    try {
      if (gone) await open(5000);
      const h = await hello();
      say("back after the restart");
      return h;
    } catch (e) {
      if (performance.now() > until) throw e;
      try { sock.destroy(); } catch {}
      gone = true;
      await new Promise((r) => setTimeout(r, 1000));
    }
  }
}

try {
  await open(30000);
  if (cmd === "hello") {
    const id = await client.identity();
    say("identity: " + (id ? D.toHex(id) : "no answer"));
    await hello();
  } else if (cmd === "list") {
    await hello();
    for (const f of await list()) say("  " + f.name.padEnd(22) + String(f.size).padStart(9) + "  " + (f.sha256 || "-") + (f.version !== null ? "  v" + f.version : ""));
  } else if (cmd === "install") {
    const file = rest[0], name = rest[1] || basename(file);
    const data = new Uint8Array(readFileSync(file));
    const sha = new Uint8Array(createHash("sha256").update(data).digest());
    await hello();
    const ch = await client.changePacks({ files: [{ name, data, sha256: sha }], remove: [] }, {
      onStep: (stage, words) => say("step " + stage + ": " + words),
      onFile: (n, x) => { if (x && x.phase !== "data") say("  " + n + ": " + JSON.stringify(x)); },
      onAsked: (c) => say("the unit asks its owner: " + JSON.stringify(c)),
      onState: (s) => { if (s.status !== D.STATUS.asking) say("state: " + D.statusWords(s.status)); },
      saveRecord: () => true,
    });
    say("change: stage " + ch.stage + ": " + ch.words);
    for (const f of ch.files) say("  sent " + f.name + ": " + f.outcome + " " + (f.words || ""));
    if (ch.stage !== "applied") process.exit(1);
    await waitBack();
    const after = await client.checkAfterRestart(ch.record);
    say("after the restart: " + JSON.stringify(after.verdict));
    const e = after.list && after.list.entries.find((x) => x.name === name);
    const hsh = after.hashes.find((x) => x.name === name);
    say("user/pk/" + name + ": " + (e ? e.size + " bytes" : "missing") + ", sha256 " + (hsh ? hsh.sha256 : "-") + " (sent " + D.digestHex(sha) + ")");
    if (!e || !hsh || hsh.sha256.toLowerCase() !== D.digestHex(sha)) process.exit(1);
    say("INSTALLED: " + name + " is on the emulated unit's user/pk with the SHA-256 sent");
  } else if (cmd === "restart") {
    await hello();
    const n = client.takeNumber();
    sock.write(Buffer.from(D.buildMessage(D.CMD.commit, n, [])));
    const a = await queue.next(3000);
    say("commit with no payload: " + (a ? D.statusWords(D.parseAnswer(a.data).status) : "no answer"));
    const t = performance.now();                 // status until the link goes (T1 from the emulator's input script)
    while (!gone && performance.now() - t < 90000) {
      await new Promise((r) => setTimeout(r, 250));
      if (!gone) { try { sock.write(Buffer.from(D.buildMessage(D.CMD.status, client.takeNumber(), []))); } catch {} }
    }
    await waitBack();
  } else if (cmd === "soak") {
    const until = performance.now() + Number(rest[0] || 60) * 1000, every = Number(rest[1] || 0);
    let rounds = 0, hashes = 0, restarts = 0, faults = 0, asked = 0;
    const first = new Map();
    await hello();
    while (performance.now() < until) {
      try {
        const files = await list();
        for (const f of files) {                      // every round must give the same files and fingerprints
          if (!first.has(f.name)) first.set(f.name, f.sha256);
          else if (first.get(f.name) !== f.sha256) { faults++; say("soak: " + f.name + "'s SHA-256 changed: " + f.sha256); }
        }
        hashes += files.filter((f) => f.sha256).length;
        rounds++;
        if (rounds % 5 === 0) say("soak: " + rounds + " rounds, " + hashes + " hashes, " + restarts + " restarts, " + faults + " faults");
        if (every && rounds % every === 0) {          // the unit restarts in the middle of the talk
          asked++;
          say("soak: asking the unit to restart (commit, no payload)");
          sock.write(Buffer.from(D.buildMessage(D.CMD.commit, client.takeNumber(), [])));
          // the unit asks its owner (T1, pressed by the emulator's input script); the door restarts at the next
          // message after T1, so status every 250 ms as the page sends it, until the link goes
          const t = performance.now();
          while (!gone && performance.now() - t < 90000) {
            await new Promise((r) => setTimeout(r, 250));
            if (!gone) { try { sock.write(Buffer.from(D.buildMessage(D.CMD.status, client.takeNumber(), []))); } catch {} }
          }
          if (gone) {
            restarts++;
            await waitBack();
            // just after a start the door answers "not ready" to list until 4 s after its first frame (the page
            // waits too): asked again until it takes it, not counted as a fault
            for (let k = 0; k < 60; k++) {
              try { await client.listPacks(0); break; }
              catch (e) { if (!/not ready/.test(String(e && e.message))) throw e; await new Promise((r) => setTimeout(r, 1000)); }
            }
          }
          else { faults++; say("soak: the unit did not restart"); }
        }
      } catch (e) {
        if (gone) { restarts++; await waitBack(); continue; }
        faults++;
        say("soak: " + (e && e.message ? e.message : e));
        if (faults > 20) throw e;
      }
    }
    say("soak done: " + rounds + " rounds, " + hashes + " hashes, " + restarts + " restarts (" + asked + " asked), " + faults + " faults, " + client.counts.sent + " messages sent, " + client.counts.answered + " answered, " + client.counts.lostAnswers + " answers lost");
  } else throw new Error("what is " + cmd + "?");
} catch (e) {
  say("FAILED: " + (e && e.stack ? e.stack : e));
  process.exitCode = 1;
} finally {
  try { sock && sock.destroy(); } catch {}
}
if (others.length) say(others.length + " other message(s) from the unit (not the door's), the first: " + D.toHex(others[0]));
process.exit(process.exitCode ?? 0);
