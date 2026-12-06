// Frost web: Skin · Poster (data-palette="poster", color-poster.css). The board is the picture at the top of a poster;
// under it the preset's name is the headline and the pages of the app are the line-up, in columns of two, as on a gig
// poster. This builds that list: links to the same pages as the tab bar (app.js marks the one shown, [data-view]), and
// keeps their names in step with the tab bar's (the language can change). The stylesheet shows it on the poster skin alone.
export function startPoster() {
  const head = document.querySelector('#view-live .editor-heading'), nav = document.querySelectorAll('.sidebar .nav a[data-view]');
  if (!head || !nav.length || head.querySelector('.posternav')) return;
  const list = document.createElement('nav');
  list.className = 'posternav'; list.setAttribute('aria-label', 'Pages');
  (head.querySelector('.studiotitle') || head.firstElementChild).after(list);
  const draw = () => list.replaceChildren(...[...document.querySelectorAll('.sidebar .nav a[data-view]')].map(a => {
    const link = document.createElement('a');
    link.href = a.getAttribute('href'); link.dataset.view = a.dataset.view; link.textContent = a.textContent.trim();
    if (a.classList.contains('active')) { link.classList.add('active'); link.setAttribute('aria-current', 'page'); }
    return link;
  }));
  let timer = 0;
  for (const n of document.querySelectorAll('.sidebar .nav')) new MutationObserver(() => { clearTimeout(timer); timer = setTimeout(draw, 30); }).observe(n, { childList: true, subtree: true, characterData: true });
  draw();
  // the arrows beside the number load the previous / next preset: they press the selector's own buttons (#preset-prev /
  // #preset-next, live.js), which the poster hides on the editor
  const title = head.querySelector('.studiotitle'), num = title?.querySelector('.stnum');
  if (num && !title.querySelector('.posterstep')) {
    title.removeAttribute('aria-hidden');
    for (const el of title.querySelectorAll('.stnum, .stname')) el.setAttribute('aria-hidden', 'true');
    const step = document.createElement('span');
    step.className = 'posterstep'; step.setAttribute('role', 'group'); step.setAttribute('aria-label', 'Preset on the pedal');
    const arrow = (dir, label) => {
      const b = document.createElement('button');
      b.type = 'button'; b.className = 'posterarrow ' + dir; b.setAttribute('aria-label', label); b.title = label;
      b.addEventListener('click', () => document.getElementById(dir === 'prev' ? 'preset-prev' : 'preset-next')?.click());
      return b;
    };
    num.before(step);
    step.append(arrow('prev', 'Previous preset'), num, arrow('next', 'Next preset'));
  }
}
