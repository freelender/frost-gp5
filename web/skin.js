// Frost web: the skin of the drawn gear and panels (rig.css, [data-skin] on <html>). Frost is the default;
// the choice is remembered in this browser. "real", "color" and "colordark" are the Studio skin with pedals made from pictures (data-gear: real.js, color.js, real.css, color.css).
const SKINS = ['frost', 'vintage', 'noir', 'studio', 'real', 'color', 'colordark'];
const apply = skin => {
  const d = document.documentElement.dataset;
  const gear = skin === 'colordark' ? 'color' : skin;   // "colordark" is Skin · Color with data-palette="dark" (color-dark.css, color.js PAINT_DARK)
  if (gear === 'real' || gear === 'color') d.gear = gear; else delete d.gear;   // before data-skin: what watches the skin reads both
  if (skin === 'colordark') d.palette = 'dark'; else delete d.palette;
  d.skin = d.gear ? 'studio' : skin;
};
const KEY = 'frost.skin';

export function startSkins() {
  let skin = 'frost';
  try { skin = localStorage.getItem(KEY) || 'frost'; } catch {}
  if (!SKINS.includes(skin)) skin = 'frost';
  apply(skin);
  const pick = document.getElementById('skin');
  if (!pick) return;
  pick.value = skin;
  pick.addEventListener('change', () => {
    const next = SKINS.includes(pick.value) ? pick.value : 'frost';
    apply(next);
    try { localStorage.setItem(KEY, next); } catch {}
  });
}
