// OP-1 field emulator: the live view.
// Draws the device (device.svg, made by make_device.py), shows the unit's screen
// in a 480x216 canvas over the drawn display, and sends keys and encoder turns
// to the server over a WebSocket. Key numbers come from keymap.json, by name.
'use strict';
(() => {
  const $ = (id) => document.getElementById(id);
  const params = new URLSearchParams(location.search);
  const DEMO = params.get('demo');
  const SCREEN_W = 480, SCREEN_H = 216;

  const ui = {
    device: $('device'), svgwrap: $('svgwrap'), canvas: $('screen'), glare: $('glare'),
    dot: $('st-dot'), state: $('st-state'), time: $('st-time'), speed: $('st-speed'),
    fps: $('st-fps'), msg: $('st-msg'), log: $('log'), logLines: $('log-lines'),
    btnLog: $('btn-log'), btnReset: $('btn-reset'), btnHelp: $('btn-help'),
    btnBig: $('btn-big'), big: $('big'), bigCanvas: $('bigscreen'),
    key: $('st-key'), sound: $('st-sound'), btnSound: $('btn-sound'), level: $('st-level'),
    overlay: $('overlay'), sheetBody: $('sheet-body'), btnClose: $('btn-close'),
  };
  const ctx = ui.canvas.getContext('2d', { alpha: false });
  ctx.fillStyle = '#000';
  ctx.fillRect(0, 0, SCREEN_W, SCREEN_H);

  let keymap = null;            // keymap.json
  let ws = null;                // the open socket, or null
  const sentLog = [];           // the last messages sent (window.op1.sent, for checking by hand)

  // ------------------------------------------------------------ sending
  function send(msg) {
    sentLog.push(msg);
    if (sentLog.length > 200) sentLog.shift();
    if (ws && ws.readyState === WebSocket.OPEN) ws.send(JSON.stringify(msg));
  }

  // ------------------------------------------------------------ held keys
  // A key is down while anything holds it: a pointer, a computer key, or a latch.
  // Only the first holder sends the down and only the last one the up.
  const holders = new Map();    // key number -> Set of holder ids
  const keyEls = new Map();     // key number -> [element]

  // A latched key is drawn with a ring, and the status bar names shift and every latched key while they are down:
  // a turn with shift down is another turn to the unit (in its sound list, shift + blue moves the sounds, not the
  // folders, and the drum list hides the sounds), and a latch left on looks like a knob gone wrong.
  function paint(key, down) {
    const latched = down && isLatched(key);
    for (const el of keyEls.get(key) || []) { el.classList.toggle('down', down); el.classList.toggle('latched', latched); }
    showKey();
  }
  let keyText = '';             // the status bar's last key, as the server told it
  function heldNote() {
    const names = [];
    for (const [name, e] of Object.entries((keymap && keymap.keys) || {})) {
      if (e && holders.has(e.key) && (name === 'shift' || isLatched(e.key))) names.push(isLatched(e.key) ? name + ' latched' : name + ' held');
    }
    return names.join(', ');
  }
  function showKey() {
    const held = heldNote();
    if (!ui.key) return;
    ui.key.textContent = held ? (keyText ? `${held} · ${keyText}` : held) : (keyText || '–');
    ui.key.classList.toggle('held', !!held);
  }
  function hold(key, who) {
    if (key == null) return;
    let set = holders.get(key);
    if (!set) holders.set(key, (set = new Set()));
    if (set.has(who)) return;
    set.add(who);
    if (set.size === 1) send({ t: 'key', key, down: true });
    paint(key, true);
  }
  function release(key, who) {
    const set = holders.get(key);
    if (!set || !set.delete(who)) return;
    if (set.size === 0) { holders.delete(key); send({ t: 'key', key, down: false }); }
    paint(key, holders.has(key));
  }
  function isLatched(key) { const s = holders.get(key); return !!(s && s.has('latch')); }
  function toggleLatch(key) { if (isLatched(key)) release(key, 'latch'); else hold(key, 'latch'); }
  // A latch is for one action (a sticky modifier): it lets go by itself after the next key pressed and let go, knob
  // click, or knob turn. A turn is every step until the knob rests for LATCH_TURN_MS, so a whole wheel or drag
  // gesture is one turn. A second right-click lets a latch go before that. For shift over several actions, hold
  // the computer's Shift key.
  const LATCH_TURN_MS = 400;
  let latchTimer = 0;
  function spendLatches(except) {
    clearTimeout(latchTimer); latchTimer = 0;
    for (const key of [...holders.keys()]) if (key !== except && isLatched(key)) release(key, 'latch');
  }
  function spendLatchesSoon() {
    clearTimeout(latchTimer);
    latchTimer = setTimeout(spendLatches, LATCH_TURN_MS);
  }
  function releaseAll() {
    for (const key of [...holders.keys()]) {
      holders.delete(key);
      send({ t: 'key', key, down: false });
      paint(key, false);
    }
    kbdHeld.clear();
  }
  function forgetAll() {           // the server went away: clear without sending
    const keys = [...holders.keys()];
    holders.clear();
    for (const key of keys) paint(key, false);
    kbdHeld.clear();
  }

  // ------------------------------------------------------------ encoders
  const knobAngle = [0, 0, 0, 0];
  const knobRot = [];
  const wheelAcc = [0, 0, 0, 0];
  const wheelLast = [0, 0, 0, 0];
  function turn(i, steps) {
    if (!steps) return;
    send({ t: 'turn', knob: i, steps });
    spendLatchesSoon();
    knobAngle[i] += steps * 15;
    if (knobRot[i]) knobRot[i].setAttribute('transform', `rotate(${knobAngle[i]})`);
  }
  function knobPress(i) { return keymap && keymap.knobs && keymap.knobs[i] ? keymap.knobs[i].press : null; }

  // ------------------------------------------------------------ the device
  async function loadDevice() {
    const [svgText, km] = await Promise.all([
      fetch('device.svg').then((r) => { if (!r.ok) throw new Error('device.svg ' + r.status); return r.text(); }),
      fetch('keymap.json').then((r) => (r.ok ? r.json() : null)).catch(() => null),
    ]);
    keymap = km;
    ui.svgwrap.innerHTML = svgText;
    const svg = ui.svgwrap.querySelector('svg');
    placeOver(svg, svg.querySelector('#screen-area'), ui.canvas);
    placeOver(svg, svg.querySelector('#glass-area'), ui.glare);
    svg.querySelector('#grainImg').setAttribute('href', grainTile());
    bindControls(svg);
    if (!keymap) setMsg('keymap.json not loaded: the keys do nothing');
    new ResizeObserver(updateScreenScaling).observe(ui.canvas);
  }

  function placeOver(svg, rect, el) {
    const vb = svg.viewBox.baseVal;
    const x = +rect.getAttribute('x'), y = +rect.getAttribute('y');
    const w = +rect.getAttribute('width'), h = +rect.getAttribute('height');
    el.style.left = ((x - vb.x) / vb.width) * 100 + '%';
    el.style.top = ((y - vb.y) / vb.height) * 100 + '%';
    el.style.width = (w / vb.width) * 100 + '%';
    el.style.height = (h / vb.height) * 100 + '%';
  }

  // Nearest neighbour when the screen is drawn at one device pixel per unit pixel or
  // more; below that (a narrow window), smoothing keeps TE's one-pixel lines visible.
  function updateScreenScaling() {
    const scale = (ui.canvas.getBoundingClientRect().width * (window.devicePixelRatio || 1)) / SCREEN_W;
    ui.canvas.classList.toggle('smooth', scale < 1);
  }

  // Fine bead-blast grain for the aluminium, made here (no image file).
  function grainTile() {
    const n = 160, c = document.createElement('canvas');
    c.width = c.height = n;
    const g = c.getContext('2d'), img = g.createImageData(n, n), d = img.data;
    for (let i = 0; i < n * n; i++) {
      const r = Math.random(), v = r < 0.5 ? 0 : 255;
      d[i * 4] = d[i * 4 + 1] = d[i * 4 + 2] = v;
      d[i * 4 + 3] = Math.round(Math.pow(Math.abs(r - 0.5) * 2, 2.2) * 70);
    }
    g.putImageData(img, 0, 0);
    return c.toDataURL('image/png');
  }

  function bindControls(svg) {
    for (const el of svg.querySelectorAll('.ctl.key')) {
      const name = el.dataset.name;
      const entry = keymap && keymap.keys ? keymap.keys[name] : null;
      if (!entry) { el.classList.add('unbound'); continue; }
      const key = entry.key;
      if (!keyEls.has(key)) keyEls.set(key, []);
      keyEls.get(key).push(el);
      bindKey(el, key);
    }
    for (const el of svg.querySelectorAll('.ctl.knob')) {
      const i = +el.dataset.knob;
      knobRot[i] = el.querySelector('.rot');
      const press = knobPress(i);
      if (press != null) {
        if (!keyEls.has(press)) keyEls.set(press, []);
        keyEls.get(press).push(el);
      }
      bindKnob(el, i);
    }
    bindVolume();
    svg.addEventListener('contextmenu', (e) => e.preventDefault());
  }

  function bindKey(el, key) {
    const swallow = new Set();     // pointers whose press only undid a latch
    el.addEventListener('pointerdown', (e) => {
      if (e.button !== 0) return;  // the right button latches (contextmenu)
      e.preventDefault();
      if (isLatched(key) && !e.ctrlKey) { release(key, 'latch'); swallow.add(e.pointerId); return; }
      el.setPointerCapture(e.pointerId);
      hold(key, 'ptr' + e.pointerId);
    });
    const end = (e) => {
      if (swallow.delete(e.pointerId)) return;
      const held = holders.has(key) && holders.get(key).has('ptr' + e.pointerId);
      release(key, 'ptr' + e.pointerId);
      if (held) spendLatches(key);
    };
    el.addEventListener('pointerup', end);
    el.addEventListener('pointercancel', end);
    el.addEventListener('lostpointercapture', end);
    el.addEventListener('contextmenu', (e) => { e.preventDefault(); toggleLatch(key); });
  }

  function bindKnob(el, i) {
    const DRAG_PX = 12, MOVE_SLOP = 4, HOLD_MS = 300;
    let drag = null;
    el.addEventListener('pointerdown', (e) => {
      if (e.button !== 0) return;
      e.preventDefault();
      const press = knobPress(i);
      if (press != null && isLatched(press) && !e.ctrlKey) { release(press, 'latch'); return; }
      el.setPointerCapture(e.pointerId);
      drag = { id: e.pointerId, y0: e.clientY, last: e.clientY, acc: 0, moved: false, held: false, timer: 0 };
      const d = drag;
      d.timer = setTimeout(() => { if (drag === d && !d.moved && press != null) { d.held = true; hold(press, 'kptr'); } }, HOLD_MS);
    });
    el.addEventListener('pointermove', (e) => {
      if (!drag || e.pointerId !== drag.id) return;
      if (Math.abs(e.clientY - drag.y0) > MOVE_SLOP) drag.moved = true;
      drag.acc += drag.last - e.clientY;          // upwards = clockwise = value up
      drag.last = e.clientY;
      const steps = Math.trunc(drag.acc / DRAG_PX);
      if (steps) { drag.acc -= steps * DRAG_PX; turn(i, steps); }
    });
    const end = (e) => {
      if (!drag || e.pointerId !== drag.id) return;
      const d = drag;
      drag = null;
      clearTimeout(d.timer);
      const press = knobPress(i);
      if (d.held) { release(press, 'kptr'); spendLatches(press); }
      else if (!d.moved && press != null && e.type === 'pointerup') {
        hold(press, 'kclick');
        setTimeout(() => { release(press, 'kclick'); spendLatches(press); }, 90);
      }
    };
    el.addEventListener('pointerup', end);
    el.addEventListener('pointercancel', end);
    el.addEventListener('lostpointercapture', end);
    el.addEventListener('contextmenu', (e) => { e.preventDefault(); const p = knobPress(i); if (p != null) toggleLatch(p); });
    el.addEventListener('wheel', (e) => {
      e.preventDefault();
      const now = performance.now();
      if (now - wheelLast[i] > 600) wheelAcc[i] = 0;
      wheelLast[i] = now;
      let steps = 0;
      if (e.deltaMode === 1) steps = -Math.sign(e.deltaY) * Math.max(1, Math.round(Math.abs(e.deltaY) / 3));
      else if (e.deltaMode === 2) steps = -Math.sign(e.deltaY);
      else if (e.wheelDeltaY && Math.abs(e.wheelDeltaY) % 120 === 0 && Math.abs(e.deltaY) >= 40) {
        steps = Math.round(e.wheelDeltaY / 120);    // a mouse wheel: one step a notch
      } else {
        wheelAcc[i] -= e.deltaY;                     // a trackpad: one step per 50 px
        steps = Math.trunc(wheelAcc[i] / 50);
        wheelAcc[i] -= steps * 50;
      }
      turn(i, steps);
    }, { passive: false });
  }

  // ------------------------------------------------------------ computer keyboard
  // By physical key (event.code), so it holds on any layout and with Shift held.
  const PIANO_CODES = [
    ['KeyZ', 'p0'], ['KeyS', 'p1'], ['KeyX', 'p2'], ['KeyD', 'p3'], ['KeyC', 'p4'], ['KeyF', 'p5'],
    ['KeyV', 'p6'], ['KeyB', 'p7'], ['KeyH', 'p8'], ['KeyN', 'p9'], ['KeyJ', 'p10'], ['KeyM', 'p11'],
    ['KeyQ', 'p12'], ['Digit2', 'p13'], ['KeyW', 'p14'], ['Digit3', 'p15'], ['KeyE', 'p16'], ['Digit4', 'p17'],
    ['KeyR', 'p18'], ['KeyT', 'p19'], ['Digit6', 'p20'], ['KeyY', 'p21'], ['Digit7', 'p22'], ['KeyU', 'p23'],
  ];
  const KEY_CODES = {
    Space: 'play', Enter: 'stop', NumpadEnter: 'stop', Backspace: 'rec',
    ArrowLeft: 'oct_down', ArrowRight: 'oct_up', ArrowUp: 'lift', ArrowDown: 'drop', Comma: 'split',
    ShiftLeft: 'shift', ShiftRight: 'shift',
    F1: 'synth', F2: 'drum', F3: 'tape', F4: 'mixer', F5: 't1', F6: 't2', F7: 't3', F8: 't4',
    Tab: 'help', Backquote: 'metronome', Backslash: 'seq', Equal: 'mic', BracketRight: 'com',
  };
  for (const [code, name] of PIANO_CODES) KEY_CODES[code] = name;
  const ALT_CODES = {};               // Alt (Option) + 1..8: the sound keys
  for (let n = 1; n <= 8; n++) ALT_CODES['Digit' + n] = 's' + n;
  // encoders: number row presses, the row below turns clockwise, the next one back
  const KNOB_CODES = [
    { press: 'Digit8', cw: 'KeyI', ccw: 'KeyK' },
    { press: 'Digit9', cw: 'KeyO', ccw: 'KeyL' },
    { press: 'Digit0', cw: 'KeyP', ccw: 'Semicolon' },
    { press: 'Minus', cw: 'BracketLeft', ccw: 'Quote' },
  ];
  const TURN_CODES = {}, PRESS_CODES = {};
  KNOB_CODES.forEach((k, i) => { TURN_CODES[k.cw] = [i, 1]; TURN_CODES[k.ccw] = [i, -1]; PRESS_CODES[k.press] = i; });

  const kbdHeld = new Map();          // code -> key number it holds
  function keyFor(name) { const e = keymap && keymap.keys && keymap.keys[name]; return e ? e.key : null; }

  function onKeyDown(e) {
    if (overlayOpen()) {
      if (e.code === 'Escape' || e.code === 'Slash') { e.preventDefault(); closeHelp(); }
      return;
    }
    if (e.metaKey || e.ctrlKey) return;               // leave the browser's shortcuts alone
    if (e.code === 'Slash') { e.preventDefault(); openHelp(); return; }
    if (e.target && /^(INPUT|TEXTAREA|SELECT)$/.test(e.target.tagName)) return;
    if (TURN_CODES[e.code] && !e.altKey) {            // repeats keep turning
      e.preventDefault();
      const [i, dir] = TURN_CODES[e.code];
      turn(i, dir);
      return;
    }
    let key = null;
    if (e.altKey && ALT_CODES[e.code]) key = keyFor(ALT_CODES[e.code]);
    else if (PRESS_CODES[e.code] != null && !e.altKey) key = knobPress(PRESS_CODES[e.code]);
    else if (KEY_CODES[e.code]) key = keyFor(KEY_CODES[e.code]);
    else return;
    e.preventDefault();
    if (e.repeat || kbdHeld.has(e.code)) return;      // no second down on key repeat
    if (key == null) return;
    kbdHeld.set(e.code, key);
    hold(key, 'kbd:' + e.code);
  }
  function onKeyUp(e) {
    const key = kbdHeld.get(e.code);
    if (key == null) return;
    e.preventDefault();
    kbdHeld.delete(e.code);
    release(key, 'kbd:' + e.code);
    if (!/^Shift/.test(e.code)) spendLatches(key);
  }
  window.addEventListener('keydown', onKeyDown);
  window.addEventListener('keyup', onKeyUp);
  window.addEventListener('blur', releaseAll);
  document.addEventListener('visibilitychange', () => { if (document.hidden) releaseAll(); });

  // ------------------------------------------------------------ help overlay
  const kb = (...ks) => ks.map((k) => `<kbd>${k}</kbd>`).join(' ');
  function unprovedMark(names) {
    if (!keymap || !keymap.keys) return '';
    return names.some((n) => keymap.keys[n] && keymap.keys[n].proved === false)
      ? '<span class="mark" title="key number not confirmed on a unit yet">°</span>' : '';
  }
  function row(label, names, keys) { return `<tr><td>${label}${unprovedMark(names)}</td><td>${keys}</td></tr>`; }
  const pianoNames = (a, b) => Array.from({ length: b - a + 1 }, (_, i) => 'p' + (a + i));
  function buildHelp() {
    const sections = [
      ['Piano', [
        row('F3 – E4, white', pianoNames(0, 11), kb('Z', 'X', 'C', 'V', 'B', 'N', 'M')),
        row('F3 – E4, sharps', pianoNames(0, 11), kb('S', 'D', 'F', 'H', 'J')),
        row('F4 – E5, white', pianoNames(12, 23), kb('Q', 'W', 'E', 'R', 'T', 'Y', 'U')),
        row('F4 – E5, sharps', pianoNames(12, 23), kb('2', '3', '4', '6', '7')),
        row('octave down, up', ['oct_down', 'oct_up'], kb('←', '→')),
        row('shift', ['shift'], kb('Shift')),
      ]],
      ['Transport and modes', [
        row('play, stop', ['play', 'stop'], kb('Space') + ' ' + kb('Enter')),
        row('record', ['rec'], kb('Backspace')),
        row('synth, drum, tape, mixer', ['synth', 'drum', 'tape', 'mixer'], kb('F1', 'F2', 'F3', 'F4')),
        row('T1 – T4', ['t1', 't2', 't3', 't4'], kb('F5', 'F6', 'F7', 'F8')),
        row('help, metronome', ['help', 'metronome'], kb('Tab') + ' ' + kb('`')),
      ]],
      ['Encoders: press · turn up · turn down', [
        row('blue', [], kb('8', 'I', 'K')),
        row('ochre', [], kb('9', 'O', 'L')),
        row('grey', [], kb('0', 'P', ';')),
        row('orange', [], kb('-', '[', "'")),
      ]],
      ['Sound keys and editing', [
        row('sound keys 1 – 8', ['s1', 's2', 's3', 's4', 's5', 's6', 's7', 's8'], kb('Alt') + ' + ' + kb('1') + ' … ' + kb('8')),
        row('sequencer', ['seq'], kb('\\')),
        row('lift, drop', ['lift', 'drop'], kb('↑', '↓')),
        row('split', ['split'], kb(',')),
        row('input, COM', ['mic', 'com'], kb('=') + ' ' + kb(']')),
      ]],
    ];
    let html = sections.map(([title, rows]) =>
      `<section><h3>${title}</h3><table>${rows.join('')}</table></section>`).join('');
    html += `<section class="wide"><h3>Mouse</h3>
      <p>Click a key to press it; it stays down while the button is held.</p>
      <p>Right-click a key to latch it down for the next action: right-click shift, then click the metronome key. The latch lets go by itself after that key, knob click or knob turn; a second right-click lets it go before. A latched key has a ring and the status bar names it. For shift over several actions, hold the computer’s Shift key.</p>
      <p>On an encoder: the wheel or a drag up and down turns it, a click presses it, a long click holds it.</p>
      <p>${kb('?')} or ${kb('/')} opens this page, ${kb('Esc')} closes it.</p>
      <p>The button “screen” shows the unit’s screen large, pixel for pixel. The volume knob sets the level of the sound this page plays (wheel or drag); on the unit it works after the firmware, so the unit itself is not told.</p>
      ${keymap ? '<p class="unproved"><span class="mark">°</span> key number not confirmed on a unit yet</p>' : ''}
    </section>`;
    ui.sheetBody.innerHTML = html;
  }
  function overlayOpen() { return !ui.overlay.hidden; }
  function openHelp() { releaseAll(); buildHelp(); ui.overlay.hidden = false; ui.btnClose.focus(); }
  function closeHelp() { ui.overlay.hidden = true; ui.btnHelp.focus(); ui.btnHelp.blur(); }
  ui.btnHelp.addEventListener('click', openHelp);
  ui.btnClose.addEventListener('click', closeHelp);
  ui.overlay.addEventListener('pointerdown', (e) => { if (e.target === ui.overlay) closeHelp(); });

  // ------------------------------------------------------------ status, log
  function fmtTime(ms) {
    if (ms == null || !isFinite(ms)) return '–';
    const t = ms / 1000, h = Math.floor(t / 3600), m = Math.floor((t % 3600) / 60), s = t % 60;
    const ss = s.toFixed(1).padStart(4, '0');
    return h ? `${h}:${String(m).padStart(2, '0')}:${ss}` : `${m}:${ss}`;
  }
  function setState(state) {
    ui.state.textContent = state;
    ui.dot.className = 'dot ' + state;
  }
  function setMsg(text) { ui.msg.textContent = text || ''; }
  let lastSpeed = 0;
  function onStatus(s) {
    if (s.state) setState(s.state);
    if (s.unit_ms != null) ui.time.textContent = fmtTime(s.unit_ms);
    if (s.speed != null) { lastSpeed = +s.speed; ui.speed.textContent = lastSpeed.toFixed(2) + '×'; }
    if (s.fps != null) {
      ui.fps.textContent = (+s.fps).toFixed(0);
      ui.fps.title = `the unit draws ${(+s.fps).toFixed(1)} frames a second of its own time; ${s.sent_fps ?? '–'} reach this page a second`;
    }
    // the last key the server handed on, and whether the unit's key thread has taken it
    if (s.last != null || s.sent != null) {
      const waiting = (s.kq || 0) + (s.pending || 0);
      const what = s.last || s.sent || '–';
      keyText = waiting ? `${what.replace(/ at \d+ ms$/, '')} · ${waiting} waiting` : what.replace(/ at \d+ ms$/, '') + (s.last ? ' · taken' : '');
      showKey();
      ui.key.classList.toggle('waiting', waiting > 0 && (s.stuck_ms || 0) >= 1000);
    }
    if (s.tx_peak_db != null) {
      ui.level.textContent = s.tx_peak_db <= -100 ? 'silent' : `${(+s.tx_peak_db).toFixed(0)} dB`;
      ui.level.title = `the unit's output since the last status: peak ${(+s.tx_peak_db).toFixed(1)} dBFS, RMS ${(+s.tx_rms_db).toFixed(1)} dBFS`;
    }
    setMsg(s.msg);
    ui.msg.classList.toggle('alert', (s.stuck_ms || 0) >= 2000 || s.state === 'stopped' || s.state === 'error');
    soundStatus();
  }
  const LOG_MAX = 2000;
  function addLog(line) {
    const el = ui.logLines;
    const atEnd = el.scrollTop + el.clientHeight >= el.scrollHeight - 4;
    el.append(line + '\n');
    while (el.childNodes.length > LOG_MAX) el.removeChild(el.firstChild);
    if (atEnd) el.scrollTop = el.scrollHeight;
  }
  ui.btnLog.addEventListener('click', () => {
    ui.log.hidden = !ui.log.hidden;
    ui.btnLog.setAttribute('aria-pressed', String(!ui.log.hidden));
    if (!ui.log.hidden) ui.logLines.scrollTop = ui.logLines.scrollHeight;
  });
  ui.btnReset.addEventListener('click', () => { releaseAll(); send({ t: 'reset' }); });

  // The screen large, below the device: a whole number of device pixels per unit
  // pixel, as big as fits the page width and about half the window's height.
  const bigCtx = ui.bigCanvas.getContext('2d', { alpha: false });
  function mirror() { if (!ui.big.hidden) bigCtx.drawImage(ui.canvas, 0, 0); }
  function sizeBig() {
    if (ui.big.hidden) return;
    const dpr = window.devicePixelRatio || 1;
    const room = Math.min(ui.big.clientWidth - 14, (window.innerHeight * 0.5) * (SCREEN_W / SCREEN_H)) * dpr;
    const k = Math.max(1, Math.floor(room / SCREEN_W));
    ui.bigCanvas.style.width = (SCREEN_W * k) / dpr + 'px';
    ui.bigCanvas.style.height = (SCREEN_H * k) / dpr + 'px';
  }
  ui.btnBig.addEventListener('click', () => {
    ui.big.hidden = !ui.big.hidden;
    ui.btnBig.setAttribute('aria-pressed', String(!ui.big.hidden));
    sizeBig();
    mirror();
  });
  window.addEventListener('resize', sizeBig);
  // A page button keeps no focus, so Space and Enter always reach the unit.
  for (const b of document.querySelectorAll('#actions button')) {
    if (b !== ui.btnHelp) b.addEventListener('click', () => b.blur());
  }

  // ------------------------------------------------------------ the screen
  const lut = new Uint32Array(65536);    // RGB565 -> RGBA (bits replicated), little-endian
  for (let v = 0; v < 65536; v++) {
    const r5 = v >> 11, g6 = (v >> 5) & 63, b5 = v & 31;
    const r = (r5 << 3) | (r5 >> 2), g = (g6 << 2) | (g6 >> 4), b = (b5 << 3) | (b5 >> 2);
    lut[v] = (255 << 24) | (b << 16) | (g << 8) | r;
  }
  const frameImg = ctx.createImageData(SCREEN_W, SCREEN_H);
  const frame32 = new Uint32Array(frameImg.data.buffer);
  let pending = null, decoding = false;

  function onFrame(buf) {
    if (new Uint8Array(buf, 0, 1)[0] === 2) { onSound(buf); return; }
    pending = buf; if (!decoding) pump();
  }

  // ------------------------------------------------------------ sound
  // Blocks of the unit's output (SPORT0's slots 0 and 1, 16-bit stereo at 44.1 kHz) come as binary messages of
  // type 2. They play through an AudioWorklet with a small buffer; when the emulator runs slower than real time the
  // buffer runs dry and there are gaps: the status says so instead of glitching silently.
  let sound = null;
  const WORKLET = `class P extends AudioWorkletProcessor {
    constructor() { super(); this.q = []; this.off = 0; this.have = 0; this.run = false; this.gaps = 0;
      this.port.onmessage = (e) => { this.q.push(e.data); this.have += e.data.length / 2;
        while (this.have > 44100 * 0.6) { const b = this.q.shift(); this.have -= (b.length - this.off) / 2; this.off = 0; } }; }
    process(inputs, outputs) {
      const L = outputs[0][0], R = outputs[0][1] || outputs[0][0], n = L.length;
      if (!this.run && this.have >= 44100 * 0.12) this.run = true;
      for (let i = 0; i < n; i++) {
        if (!this.run || !this.q.length) { L[i] = 0; R[i] = 0; continue; }
        const b = this.q[0]; L[i] = b[this.off] / 32768; R[i] = b[this.off + 1] / 32768;
        this.off += 2; this.have--;
        if (this.off >= b.length) { this.q.shift(); this.off = 0; }
      }
      if (this.run && !this.q.length) { this.run = false; this.gaps++; this.port.postMessage(this.gaps); }
      return true;
    }
  }
  registerProcessor('op1-sound', P);`;
  // ------------------------------------------------------------ the volume knob: the browser's playback level
  // On the unit the volume knob sets the output's loudness after the firmware (the firmware never reads it), so the
  // emulator has nothing to send: here it sets the level of the sound the page plays (0 .. 1 in 32 steps, kept in
  // this browser). The unit's output level in the status line is the unit's, before this knob.
  let volume = 0.8;
  try { const v = parseFloat(localStorage.getItem('op1emu.volume')); if (v >= 0 && v <= 1) volume = v; } catch (err) { /* no storage */ }
  function volumeGain() { return volume * volume; }          // a curve close to the ear's
  function setVolume(v) {
    volume = Math.min(1, Math.max(0, Math.round(v * 32) / 32));
    try { localStorage.setItem('op1emu.volume', String(volume)); } catch (err) { /* no storage */ }
    if (sound) sound.gain.gain.setTargetAtTime(volumeGain(), sound.ac.currentTime, 0.02);
    const knob = ui.svgwrap.querySelector('.volknob');
    const rot = knob && knob.querySelector('.volrot');
    if (rot) rot.setAttribute('transform', `rotate(${(-135 + 270 * volume).toFixed(1)} ${knob.dataset.cx} 0)`);
    if (knob) { const t = knob.querySelector('title'); if (t) t.textContent = `volume ${Math.round(volume * 100)}% (the browser's playback level)`; }
  }
  function bindVolume() {
    const knob = ui.svgwrap.querySelector('.volknob');
    if (!knob) return;
    knob.style.cursor = 'ns-resize';
    let drag = null;
    knob.addEventListener('pointerdown', (e) => {
      if (e.button !== 0) return;
      e.preventDefault();
      knob.setPointerCapture(e.pointerId);
      drag = { id: e.pointerId, last: e.clientY, acc: 0 };
    });
    knob.addEventListener('pointermove', (e) => {
      if (!drag || e.pointerId !== drag.id) return;
      drag.acc += drag.last - e.clientY;
      drag.last = e.clientY;
      const steps = Math.trunc(drag.acc / 6);
      if (steps) { drag.acc -= steps * 6; setVolume(volume + steps / 32); }
    });
    const end = (e) => { if (drag && e.pointerId === drag.id) drag = null; };
    knob.addEventListener('pointerup', end);
    knob.addEventListener('pointercancel', end);
    knob.addEventListener('wheel', (e) => {
      e.preventDefault();
      setVolume(volume + (e.deltaY < 0 ? 1 : -1) / 32);
    }, { passive: false });
    setVolume(volume);
  }
  async function soundOn() {
    const ac = new AudioContext({ sampleRate: 44100, latencyHint: 'interactive' });
    const url = URL.createObjectURL(new Blob([WORKLET], { type: 'text/javascript' }));
    await ac.audioWorklet.addModule(url);
    const node = new AudioWorkletNode(ac, 'op1-sound', { numberOfInputs: 0, outputChannelCount: [2] });
    const gain = ac.createGain();
    gain.gain.value = volumeGain();
    node.connect(gain);
    gain.connect(ac.destination);
    sound = { ac, node, gain, gaps: 0 };
    node.port.onmessage = (e) => { if (sound) sound.gaps = e.data; };
    ui.btnSound.setAttribute('aria-pressed', 'true');
    soundStatus();
  }
  function soundOff() {
    if (sound) sound.ac.close();
    sound = null;
    ui.btnSound.setAttribute('aria-pressed', 'false');
    soundStatus();
  }
  function onSound(buf) {
    if (!sound) return;
    const pcm = new Int16Array(buf.slice(5));
    sound.node.port.postMessage(pcm, [pcm.buffer]);
  }
  function soundStatus() {
    ui.sound.hidden = !sound;
    if (!sound) return;
    ui.sound.textContent = lastSpeed && lastSpeed < 0.97
      ? `sound: the unit runs at ${lastSpeed.toFixed(2)}× real time, so it has gaps (${sound.gaps})`
      : 'sound on';
  }
  ui.btnSound.addEventListener('click', () => { ui.btnSound.blur(); if (sound) soundOff(); else soundOn().catch((err) => setMsg('sound: ' + err.message)); });
  async function pump() {
    decoding = true;
    while (pending) {
      const b = pending;
      pending = null;              // a newer frame replaces one not drawn yet
      try { await drawFrame(b); } catch (err) { console.warn('frame', err); }
    }
    decoding = false;
  }
  async function drawFrame(buf) {
    const head = new DataView(buf, 0, 5);
    if (head.getUint8(0) !== 1) return;
    const unitMs = head.getUint32(1, true);
    const stream = new Blob([new Uint8Array(buf, 5)]).stream().pipeThrough(new DecompressionStream('deflate'));
    const px = await new Response(stream).arrayBuffer();
    if (px.byteLength !== SCREEN_W * SCREEN_H * 2) { console.warn('frame size', px.byteLength); return; }
    const src = new Uint16Array(px);
    for (let i = 0; i < src.length; i++) frame32[i] = lut[src[i]];
    ctx.putImageData(frameImg, 0, 0);
    mirror();
    ui.time.textContent = fmtTime(unitMs);
  }

  // ------------------------------------------------------------ connection
  let backoff = 500;
  function wsUrl() {
    return (location.protocol === 'https:' ? 'wss://' : 'ws://') + location.host +
      location.pathname.replace(/[^/]*$/, '') + 'ws';
  }
  function connect() {
    setState('connecting');
    let sock;
    try { sock = new WebSocket(wsUrl()); } catch (err) { retry(); return; }
    sock.binaryType = 'arraybuffer';
    sock.onopen = () => { ws = sock; backoff = 500; setState('connected'); setMsg(''); };
    sock.onmessage = (e) => {
      if (typeof e.data !== 'string') { onFrame(e.data); return; }
      let m;
      try { m = JSON.parse(e.data); } catch { return; }
      if (m.t === 'status') onStatus(m);
      else if (m.t === 'log' && typeof m.line === 'string') addLog(m.line);
    };
    sock.onclose = () => {
      if (ws === sock) ws = null;
      forgetAll();
      setState('offline');
      setMsg('reconnecting in ' + (backoff / 1000).toFixed(1) + ' s');
      retry();
    };
    sock.onerror = () => {};
  }
  function retry() { setTimeout(connect, backoff); backoff = Math.min(backoff * 2, 8000); }

  function startDemo(url) {
    setState('demo');
    setMsg('a still screen, not connected');
    const img = new Image();
    img.onload = () => { ctx.imageSmoothingEnabled = false; ctx.drawImage(img, 0, 0, SCREEN_W, SCREEN_H); mirror(); };
    img.onerror = () => setMsg('demo image not found: ' + url);
    img.src = url;
  }

  // ------------------------------------------------------------ start
  window.op1 = { sent: sentLog, holders, turn, releaseAll };
  loadDevice().then(() => {
    if (DEMO) startDemo(DEMO);
    else if (location.protocol === 'file:') { setState('offline'); setMsg('open this page from the server'); }
    else connect();
  }).catch((err) => { setState('error'); setMsg(String(err.message || err)); });
})();
