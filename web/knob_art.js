// Pixel-art knobs of the Studio pedals: { id: { pivot: [px, py], base(x, y), turn(x, y) } } (the contract is in knobs.js).
const TAU = Math.PI * 2, BLACK = '#050505';
const ang = (x, y) => Math.atan2(x, -y), rad = (x, y) => Math.hypot(x, y);
const clamp = (v, a, b) => (v < a ? a : v > b ? b : v);
const wed = (a, cs, off = 0) => { const t = ((a + off) % TAU + TAU) % TAU; return cs[Math.floor((t / TAU) * cs.length) % cs.length]; };
const seg = (x, y, r0, r1) => Math.hypot(x, y - clamp(y, -r1, -r0));
const line = (x, y, r0, r1, w = 1.5) => seg(x, y, r0, r1) <= w;
const top = (x, y) => Math.hypot(x, y + 4), wall = (x, y) => Math.hypot(x, y - clamp(y, -4, 5));   // a knob seen from slightly above: round top at (0, -4), side wall below
const ribs = (x, a, b) => Math.floor((x + 24) / 3) % 2 ? a : b;
const TICKS = [0];
for (let i = 0; i < 10; i++) TICKS.push(((-135 + i * 30) * Math.PI) / 180);
const tickAt = (x, y) => {
  for (let i = 0; i < TICKS.length; i++) {
    const a = TICKS[i], rd = x * Math.sin(a) - y * Math.cos(a), pd = x * Math.cos(a) + y * Math.sin(a);
    if (rd >= (i ? 17 : 13.6) && rd <= 20 && Math.abs(pd) <= (i ? 1 : 1.8)) return i === 0 ? '#ffffff' : '#cfcfcf';
  }
  return null;
};
export const KNOB_ART = {
  flutedsilver: { pivot: [0, 0],
    base(x, y) { const r = rad(x, y); if (r > 21) return null; return r > 19.5 ? BLACK : r > 18.7 ? '#1b1b1e' : '#2c2c30'; },
    turn(x, y) { const r = rad(x, y), a = ang(x, y), R = 19 + 1.6 * Math.cos(7 * a); if (r > R) return null;
      if (r <= 10) return r > 8.7 ? BLACK : wed(a, ['#d8d8d8', '#b4b4b4', '#8f8f8f', '#c6c6c6'], Math.PI / 4);
      if (line(x, y, 13, 16.5, 1.5)) return '#ffffff';
      return r > R - 1.4 ? BLACK : r > R - 3 ? '#5c5c64' : '#3d3d43'; } },
  fluted: { pivot: [0, 0],
    base(x, y) { const r = rad(x, y); if (r > 22) return null; return r > 20.5 ? BLACK : r > 19 ? '#1b1b1e' : '#2c2c30'; },
    turn(x, y) { const r = rad(x, y), a = ang(x, y), R = 19 + 2.2 * Math.cos(8 * a); if (r > R) return null;
      if (line(x, y, 4, 17, 1.6)) return '#ffffff';
      return r > R - 1.6 ? BLACK : r > R - 3.5 ? '#5c5c64' : '#3d3d43'; } },
  teardrop: { pivot: [0, 0],
    base(x, y) { const d = Math.hypot(x, y - 3); if (d > 18) return null; return d > 16.5 ? BLACK : '#2a0d10'; },
    turn(x, y) { const r = rad(x, y), tw = y < -8 ? 14 * clamp((y + 23) / 15, 0, 1) ** 1.5 : -1, ax = Math.abs(x);
      if (r > 17 && (tw < 0 || ax > tw || y < -22.8)) return null;
      const inTip = tw >= 0 && ax <= tw - 1.3 && y > -20;
      if (r > 15.5 && !inTip) return BLACK;
      if (line(x, y, 8, 14, 1.3)) return '#ffffff';
      if (r > 13.8) return '#7a2d33';
      return x + y > 8 ? '#3f1418' : '#5a1f24'; } },
  smooth: { pivot: [0, 0],
    base(x, y) { const r = rad(x, y); if (r > 20) return null; if (r > 18.5) return BLACK; if (r > 17.5) return '#73737b';
      return y > 9 ? '#303035' : x + y < -9 ? '#4a4a51' : '#3d3d43'; },
    turn(x, y) { return line(x, y, 10, 15, 1.1) ? '#ffffff' : null; } },
  knurled: { pivot: [0, -4],
    base(x, y) { const d = wall(x, y); if (d > 17.5) return null; return d > 16 || top(x, y) < 17 ? BLACK : ribs(x, '#3a3a40', '#1d1d20'); },
    turn(x, y) { const r = top(x, y); if (r > 15.8) return null;
      if (line(x, y + 4, 8, 14, 1.1)) return '#ffffff';
      return r > 14.6 ? '#73737b' : '#3d3d43'; } },
  dot: { pivot: [0, -4],
    base(x, y) { const d = wall(x, y); if (d > 17.5) return null; return d > 16 || top(x, y) < 17 ? BLACK : '#2a2a2e'; },
    turn(x, y) { const r = top(x, y); if (r > 15.8) return null;
      return Math.hypot(x, y + 13.5) <= 2.4 ? '#ffffff' : r > 14.6 ? '#73737b' : '#3d3d43'; } },
  chicken: { pivot: [0, 0],
    base(x, y) { const r = rad(x, y); if (r > 15) return null;
      return r > 13.5 ? BLACK : y > 8 ? '#a89a6a' : y > 1 ? '#d2c596' : '#e4d9b0'; },
    turn(x, y) { const w = 2.5 + 5.5 * clamp((y + 22) / 24, 0, 1), ax = Math.abs(x), end = Math.hypot(x, y - 8);
      if (y < -22 || (y <= 8 ? ax > w : end > 8)) return null;
      if (y < -20.5 || (y <= 8 ? ax > w - 1.5 : end > 6.5)) return BLACK;
      if (line(x, y, 12, 18, 1)) return BLACK;
      return x < -2.5 ? '#fbf6df' : x > 2.5 ? '#d2c596' : '#efe6c8'; } },
  gold: { pivot: [0, -4],
    base(x, y) { const d = wall(x, y); if (d > 17.5) return null; return d > 16 || top(x, y) < 17 ? BLACK : ribs(x, '#3a3524', '#26231a'); },
    turn(x, y) { const r = top(x, y); if (r > 15.8) return null;
      if (line(x, y + 4, 4, 14, 1.5)) return BLACK;
      return wed(ang(x, y + 4), ['#e2c47a', '#c9a555', '#a98438', '#f0d998'], Math.PI / 4); } },
  bar: { pivot: [0, 0],
    base(x, y) { const r = rad(x, y); if (r > 21) return null; if (r > 19.5) return BLACK;
      return y > 10 ? '#d8d5c2' : x + y < -12 ? '#f7f5e8' : '#ecead9'; },
    turn(x, y) { const r = rad(x, y); if (Math.abs(x) > 6 || r > 21) return null;
      if (line(x, y, 8, 20, 1.5) || r > 19.5) return BLACK;
      return x < -4 ? '#ffffff' : x > 4 ? '#bdbaa5' : '#f5f2e4'; } },
  brushed: { pivot: [0, 0],
    base(x, y) { const r = rad(x, y); if (r > 21) return null; if (r > 19.5) return BLACK;
      const t = ((ang(x, y) + Math.PI / 12) % TAU + TAU) % TAU, cs = ['#e0e0e0', '#c2c2c2', '#9a9a9a', '#b0b0b0'], ds = ['#c2c2c2', '#a6a6a6', '#858585', '#989898'];
      const j = (Math.floor((t / TAU) * 12) % 12) % 4; return Math.floor(r) % 4 === 0 ? ds[j] : cs[j]; },
    turn(x, y) { return line(x, y, 6, 19, 1.5) ? '#333333' : null; } },
  numbered: { pivot: [0, 0],
    base(x, y) { const r = rad(x, y); if (r > 12) return null; if (r > 10.5) return '#73737b';
      return x + y < -8 ? '#4a4a51' : '#3d3d43'; },
    turn(x, y) { const r = rad(x, y); if (r < 12 || r > 22) return null; if (r > 20.5 || r < 13.5) return BLACK;
      return tickAt(x, y) || '#2c2c31'; } },
  bigfluted: { pivot: [0, 0],
    base(x, y) { const r = rad(x, y); if (r > 22) return null; return r > 20.5 ? BLACK : r > 19 ? '#1b1b1e' : '#2c2c30'; },
    turn(x, y) { const r = rad(x, y), a = ang(x, y), R = 20.5 + 1.8 * Math.cos(6 * a); if (r > R) return null;
      if (r <= 12) { if (r > 10.5) return BLACK; const t = ((a + Math.PI / 10) % TAU + TAU) % TAU, k = Math.floor((t / TAU) * 10) % 10; return ['#d8d8d8', '#b4b4b4', '#8f8f8f', '#c6c6c6'][k % 4]; }
      if (line(x, y, 15, 17.5, 1.6)) return '#ffffff';
      return r > R - 1.6 ? BLACK : r > R - 3.5 ? '#5c5c64' : '#3d3d43'; } },
};
