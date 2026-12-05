// Frost web: the skin of the drawn gear and panels (rig.css, [data-skin] on <html>). Frost is the default; the choice
// is remembered in this browser. "color" and "colordark" are the painted pedals (data-skin="color" data-gear="color",
// data-palette="dark" for the dark one: color.js, color-shell.css, color-kit.css, color.css, color-ui.css, color-dark.css).
const SKINS = ['frost', 'vintage', 'noir', 'color', 'colordark', 'real'];
const KEY = 'frost.skin';
const OLD = { studio: 'color' };   // a skin that was removed: its users get Color
const apply = skin => {
  // Realistic: the Color skins' shell (data-skin="color") with its own pedals on a wooden table (data-gear="real": real.js, real.css)
  const d = document.documentElement.dataset, color = skin === 'color' || skin === 'colordark', real = skin === 'real';
  if (color || real) d.gear = real ? 'real' : 'color'; else delete d.gear;   // before data-skin: what watches the skin reads both
  if (skin === 'colordark') d.palette = 'dark'; else delete d.palette;
  d.skin = color || real ? 'color' : skin;
};

export function startSkins() {
  let skin = 'frost';
  try { skin = localStorage.getItem(KEY) || 'frost'; } catch {}
  skin = OLD[skin] || skin;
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
