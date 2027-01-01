// The screens of src/Screens.cpp, drawn in the browser: when one changes there, it has to change here too.
// The same drawing calls as Adafruit_GFX, on a 128x64 one-bit screen, with the library's own fonts.
const W = 128, H = 64;
const bytes = s => Uint8Array.from(atob(s), c => c.charCodeAt(0));
const classic = bytes(FONTS.c);
const big = {};
for (const pt of [9, 12, 18, 24]) big[pt] = { g: FONTS[pt].g, b: bytes(FONTS[pt].b) };

class Screen {
  constructor() { this.p = new Uint8Array(W * H); this.outside = 0; }
  dot(x, y, c = 1) {
    x |= 0; y |= 0;
    if (x < 0 || y < 0 || x >= W || y >= H) { this.outside++; return; }
    this.p[y * W + x] = c === 2 ? 1 - this.p[y * W + x] : c;
  }
  fill(x, y, w, h, c = 1) { for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) this.dot(x + i, y + j, c); }
  rect(x, y, w, h, c = 1) { this.fill(x, y, w, 1, c); this.fill(x, y + h - 1, w, 1, c); this.fill(x, y + 1, 1, h - 2, c); this.fill(x + w - 1, y + 1, 1, h - 2, c); }
  dots(x, y, n, vertical) { for (let i = 0; i < n; i += 3) vertical ? this.dot(x, y + i) : this.dot(x + i, y); }
  line(x0, y0, x1, y1) { // the same steps as Adafruit_GFX::writeLine
    const steep = Math.abs(y1 - y0) > Math.abs(x1 - x0);
    if (steep) [x0, y0, x1, y1] = [y0, x0, y1, x1];
    if (x0 > x1) [x0, x1, y0, y1] = [x1, x0, y1, y0];
    const dx = x1 - x0, dy = Math.abs(y1 - y0), step = y0 < y1 ? 1 : -1;
    for (let err = dx >> 1; x0 <= x1; x0++) { steep ? this.dot(y0, x0) : this.dot(x0, y0); err -= dy; if (err < 0) { y0 += step; err += dx; } }
  }
  // The built-in 5x7 font, enlarged by size. y is the top.
  text(x, y, s, size = 1, c = 1) {
    for (const ch of s) {
      for (let i = 0; i < 5; i++) for (let j = 0; j < 8; j++)
        if (classic[ch.charCodeAt(0) * 5 + i] >> j & 1) this.fill(x + i * size, y + j * size, size, size, c);
      x += 6 * size;
    }
  }
  // FreeSansBold. y is the baseline.
  bold(x, y, s, pt, c = 1) {
    for (const ch of s) {
      const [off, w, h, adv, xo, yo] = big[pt].g[ch.charCodeAt(0) - 32];
      for (let j = 0, k = 0; j < h; j++) for (let i = 0; i < w; i++, k++)
        if (big[pt].b[off + (k >> 3)] & 0x80 >> (k & 7)) this.dot(x + xo + i, y + yo + j, c);
      x += adv;
    }
  }
  icon(x, y, rows, c = 1) { rows.forEach((r, j) => [...r].forEach((v, i) => v === '#' && this.dot(x + i, y + j, c))); }
}
const boldW = (s, pt) => [...s].reduce((n, ch) => n + big[pt].g[ch.charCodeAt(0) - 32][3], 0);

const ICONS = {
  batt: ['.##...##.', '#########', '#.......#', '#.#...#.#', '###.#.###', '#.#...#.#', '#.......#', '#########', '.........'],
  temp: ['...###...', '...#.#...', '...#.###.', '...#.#...', '...#.###.', '...###...', '..#####..', '..#####..', '...###...'],
  oil: ['....#....', '....#....', '...###...', '..#####..', '..#####..', '.#######.', '.#.#####.', '..#.###..', '...###...'],
  dpf: ['.........', '#########', '#.#.#.#.#', '##.#.#.##', '#.#.#.#.#', '##.#.#.##', '#.#.#.#.#', '#########', '.........'],
  air: ['.....##..', '.......#.', '######.#.', '.......#.', '#######..', '.........', '#####....', '.....#...', '...##....'],
  gauge: ['..#####..', '.#.....#.', '#.....#.#', '#....#..#', '#...#...#', '#..###..#', '#..###..#', '.#.....#.', '..#####..'],
};

// The keys are the ones of src/Settings.cpp. name, unit, decimals, min and max come from the device;
// base and swing are for the made-up values of the previews: the car is not read during the setup.
const PIDS = {
  battery: { about: 'battery voltage', base: 14.2, swing: .15, icon: 'batt' },
  egr: { about: 'commanded EGR', base: 22, swing: 14, icon: 'air' },
  egrError: { about: 'EGR error', base: 1, swing: 9, icon: 'air' },
  manifold: { about: 'manifold pressure', base: 1.12, swing: .3, icon: 'gauge' },
  dpfLevel: { about: 'particulate filter level', base: 47, swing: 0, icon: 'dpf' },
  dpfLast: { about: 'km since the last regeneration', base: 213, swing: 0, icon: 'dpf' },
  dpfRegen: { about: 'regeneration progress', base: 0, swing: 0, icon: 'dpf' },
  coolant: { about: 'coolant temperature', base: 88, swing: 2, icon: 'temp' },
  oil: { about: 'oil temperature', base: 94, swing: 3, icon: 'oil' },
  cat11: { about: 'catalyst, bank 1 sensor 1', base: 412, swing: 25, icon: 'temp' },
  cat12: { about: 'catalyst, bank 1 sensor 2', base: 385, swing: 20, icon: 'temp' },
  cat21: { about: 'catalyst, bank 2 sensor 1', base: 301, swing: 18, icon: 'temp' },
  cat22: { about: 'catalyst, bank 2 sensor 2', base: 276, swing: 15, icon: 'temp' },
  load: { about: 'engine load', base: 38, swing: 20, icon: 'gauge' },
  rpm: { about: 'engine speed', base: 1850, swing: 520, icon: 'gauge' },
};
const simulated = (id, t) => {
  const p = PIDS[id], k = p.min + p.max + p.base;
  return p.base + p.swing * (.6 * Math.sin(t / 7 + k) + .3 * Math.sin(t / 2.3 + k) + .1 * Math.sin(t * 1.7));
};
const share = (p, v) => Math.max(0, Math.min(1, (v - p.min) / (p.max - p.min)));

// ---- shared pieces
const unitW = u => u === 'C' ? 10 : u.length * 6;
function unit(g, x, y, u) { // y is the baseline of the number beside it
  if (u === 'C') { g.rect(x, y - 7, 3, 3); g.text(x + 4, y - 7, 'C'); } else g.text(x, y - 7, u);
}
// Largest font that fits; then fewer decimals. Returns what to draw, so that rows can agree on one font.
function fit(p, v, w, fonts) {
  for (let dec = p.decimals; dec >= 0; dec--) for (const pt of fonts) {
    const s = v.toFixed(dec), full = boldW(s, pt) + 2 + unitW(p.unit);
    if (full <= w) return { s, pt, full, u: p.unit };
  }
  return { s: v.toFixed(0), pt: 9, full: boldW(v.toFixed(0), 9) + 2 + unitW(p.unit), u: p.unit };
}
function number(g, x, y, f) { g.bold(x, y, f.s, f.pt); unit(g, x + boldW(f.s, f.pt) + 2, y, f.u); }
function badges(g, x, y, st, dir = -1) { // x is the right edge, or the left one with dir 1
  const all = [st.mode === 'loop' && 'L', st.mode === 'auto' && 'A', st.dtc && '!'].filter(Boolean);
  all.forEach((b, i) => { const left = dir < 0 ? x - 9 - i * 11 : x + i * 11; g.fill(left, y, 9, 9); g.text(left + 2, y + 1, b, 1, 0); });
}
const SMALL = { L: ['#..', '#..', '#..', '#..', '###'], A: ['.#.', '#.#', '###', '#.#', '#.#'], '!': ['.#.', '.#.', '.#.', '...', '.#.'] };
function smallBadges(g, x, bottom, st) { // stacked upwards
  [st.dtc && '!', st.mode === 'loop' && 'L', st.mode === 'auto' && 'A'].filter(Boolean)
    .forEach((b, i) => { const y = bottom - 7 - i * 8; g.fill(x - 1, y - 1, 9, 9, 0); g.fill(x, y, 7, 7); g.icon(x + 2, y + 1, SMALL[b], 0); });
}
function heading(g, s, right) { g.fill(0, 0, W, 12); g.text(3, 2, s, 1, 0); g.text(W - 2 - right.length * 6, 2, right, 1, 0); }
function rows(g, st, count, h) {
  const list = st.slots.slice(0, count).map(id => ({ p: PIDS[id], v: st.value(id) }));
  const room = ({ p }) => W - p.name.length * 6 - 6;
  const fonts = h > 28 ? [18, 12, 9] : [12, 9];
  const pt = Math.min(...list.map(r => fit(r.p, r.v, room(r), fonts).pt));
  list.forEach((r, i) => {
    const top = i * h + (i && count < 3 ? 2 : i), f = fit(r.p, r.v, room(r), [pt]);
    g.text(0, top + 1, r.p.name);
    const tall = { 9: 12, 12: 16, 18: 25 }[f.pt];
    number(g, W - f.full, top + Math.floor((h - 1 + tall) / 2), f);
    if (i) g.dots(0, top - 1, W);
    if (h > 28) { g.rect(0, top + 22, 40, 5); g.fill(0, top + 22, Math.round(40 * share(r.p, r.v)), 5); }
  });
  badges(g, 0, 10, st, 1);
}

const SCREENS = [
  { id: 'S1',
    draw(g, st) {
      const p = PIDS[st.slots[0]], v = st.value(st.slots[0]), f = fit(p, v, W, [24, 18, 12]);
      g.icon(0, 0, ICONS[p.icon]); g.text(13, 1, p.name); badges(g, W, 0, st);
      number(g, Math.floor((W - f.full) / 2), f.pt === 24 ? 49 : 45, f);
      g.dots(0, 60, W); g.fill(0, 58, Math.round(W * share(p, v)), 5);
    } },
  { id: 'G1',
    draw(g, st) {
      const p = PIDS[st.slots[0]], v = st.value(st.slots[0]), f = fit(p, v, 88, [18, 12]), a = Math.PI * share(p, v), bx = -Math.cos(a), by = Math.sin(a);
      for (let y = 2; y <= 62; y++) for (let x = 4; x <= 124; x++) {
        const dx = x - 64, dy = 62 - y, r2 = dx * dx + dy * dy;
        if (r2 > 3630 || r2 < 2652) continue;
        const full = bx * dy - by * dx >= -.001, edge = r2 > 3510 || r2 < 2756;
        if (full || edge) g.dot(x, y);
      }
      g.text(64 - p.name.length * 3, 19, p.name); badges(g, W, 0, st);
      number(g, Math.floor((W - f.full) / 2), 57, f);
    } },
  { id: 'M2',
    draw(g, st) { rows(g, st, 2, 31); } },
  { id: 'M3',
    draw(g, st) { rows(g, st, 3, 21); } },
  { id: 'M4',
    draw(g, st) {
      const list = st.slots.map(id => ({ p: PIDS[id], v: st.value(id) }));
      list.forEach((r, i) => {
        const x = i % 2 * 67, y = i > 1 ? 34 : 0, f = fit(r.p, r.v, 58, [12, 9]);
        g.text(x, y, r.p.name); number(g, x, y + 27, f);
      });
      g.dots(0, 31, W); g.dots(63, 0, H, true);
      smallBadges(g, 60, 34, st);
    } },
  { id: 'S2',
    draw(g, st) {
      const id = st.slots[0], p = PIDS[id], v = st.value(id), f = fit(p, v, 66, [12, 9]);
      g.icon(0, 0, ICONS[p.icon]); badges(g, 13, 0, st, 1); g.text(0, 12, p.name); number(g, W - f.full, 17, f);
      const past = Array.from({ length: W }, (_, i) => st.value(id, (i - W + 1) * 60 / W));
      let lo = Math.min(...past), hi = Math.max(...past); const least = (p.max - p.min) / 25;
      if (hi - lo < least) { const mid = (hi + lo) / 2; lo = mid - least / 2; hi = mid + least / 2; }
      const y = n => Math.round(61 - (n - lo) / (hi - lo) * 34);
      past.forEach((n, i) => { if (i) g.line(i - 1, y(past[i - 1]), i, y(n)); for (let j = y(n) + 2; j < H; j++) if ((i + j) % 4 === 0 && i % 2 === 0) g.dot(i, j); });
      g.fill(0, 63, W, 1);
    } },
  { id: 'D2',
    draw(g, st) { heading(g, 'TROUBLE CODES', '0'); for (let i = 0; i < 5; i++) { g.line(4, 36 + i, 11, 43 + i); g.line(11, 43 + i, 25, 29 + i); } g.bold(34, 45, 'No codes', 9); } },
];
