// Frost web: Skin · Poster (data-palette="poster", color-poster.css). The board is the picture at the top of a poster;
// under it the preset's name is the headline and the pedals of the chain are listed in columns, as on a gig poster.
// This only builds that list (an <ol> after the title); the stylesheet shows it on the poster skin alone.
export function startPoster() {
  const head = document.querySelector('#view-live .editor-heading'), strip = document.getElementById('chain-strip');
  if (!head || !strip || head.querySelector('.posterchain')) return;
  const list = document.createElement('ol');
  list.className = 'posterchain'; list.setAttribute('aria-hidden', 'true');   // the blocks already say this to a screen reader
  (head.querySelector('.studiotitle') || head.firstElementChild).after(list);
  let timer = 0;
  const draw = () => {
    const names = [...strip.querySelectorAll('.block:not(.empty) .block-model-name')].map(e => e.textContent.trim()).filter(Boolean);
    list.replaceChildren(...names.map(n => Object.assign(document.createElement('li'), { textContent: n })));
  };
  new MutationObserver(() => { clearTimeout(timer); timer = setTimeout(draw, 60); }).observe(strip, { childList: true, subtree: true, characterData: true });
  draw();
}
