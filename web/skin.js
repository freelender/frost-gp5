// Frost web: the skin of the drawn gear and panels (rig.css, [data-skin] on <html>). Frost is the default;
// the choice is remembered in this browser. "real" is the Studio skin with realistic gear (data-gear="real": real.js, real.css).
const SKINS = ['frost', 'vintage', 'noir', 'studio', 'real'];
const apply = skin => {
  const d = document.documentElement.dataset;
  if (skin === 'real') d.gear = 'real'; else delete d.gear;   // before data-skin: what watches the skin reads both
  d.skin = skin === 'real' ? 'studio' : skin;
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
