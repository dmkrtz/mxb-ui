// The page expression of Check-Overlaps.ps1 (run by tools\mxbui-shot.js --eval): every visible element of a page that shows something or
// is operated (buttons, tabs, fields, lists, texts with text, pictures with a picture) against every other one of its dialog - two that
// overlap partly (more than 3 px both ways) are a finding. One lying fully inside the other is layering on purpose (a card's click area
// over its texts, a label on its box) and is not counted. Cut rows of a scrolling area (clip-path) and hidden parts are left out.
// A page that scrolls (.mx-flow-scroll): only the part of an element inside the visible area counts.
(function () {
  var W = innerWidth, H = innerHeight, out = [];
  function shows(e) {
    if (e.closest('.mx-ab-screen') || e.matches('.mx-ab-screen')) return false;
    if (e.style.clipPath) return false;
    var cs = getComputedStyle(e);
    if (cs.visibility === 'hidden' || cs.display === 'none' || +cs.opacity === 0) return false;
    for (var p = e; p && p !== document.body; p = p.parentElement) { var ps = getComputedStyle(p); if (ps.display === 'none' || ps.visibility === 'hidden' || p.hidden) return false; }
    var c = e.classList;
    if (c.contains('w-text')) return (e.textContent || '').trim() !== '';
    if (c.contains('w-bitmap')) return /url\(/.test(cs.backgroundImage) && !e.classList.contains('panel');
    if (c.contains('w-button')) return (e.textContent || '').trim() !== '' || !!e.dataset.icon || !!e.dataset.sprite;
    return c.contains('w-tab') || c.contains('w-pull') || c.contains('w-spin') || c.contains('w-slider') || c.contains('w-check') || c.contains('w-edit') || c.contains('w-list');
  }
  document.querySelectorAll('#generic .g-dlg').forEach(function (d) {
    if (getComputedStyle(d).display === 'none') return;
    var els = [];
    d.querySelectorAll('.g-item').forEach(function (e) {
      if (!shows(e)) return;
      var q = e.getBoundingClientRect(), r = { l: q.left, t: q.top, r: q.right, b: q.bottom };
      var sh = e.closest('.mx-flow-scroll');
      if (sh) { var s = sh.getBoundingClientRect(); r = { l: Math.max(r.l, s.left), t: Math.max(r.t, s.top), r: Math.min(r.r, s.right), b: Math.min(r.b, s.bottom) }; }
      if (r.r - r.l < 4 || r.b - r.t < 4 || r.r < 0 || r.b < 0 || r.l > W || r.t > H) return;
      els.push({ n: e.dataset.item || '?', l: r.l, t: r.t, r: r.r, b: r.b });
    });
    var inside = function (a, b) { return a.l >= b.l - 1 && a.t >= b.t - 1 && a.r <= b.r + 1 && a.b <= b.b + 1; };
    for (var i = 0; i < els.length; i++) for (var j = i + 1; j < els.length; j++) {
      var a = els[i], b = els[j], ix = Math.min(a.r, b.r) - Math.max(a.l, b.l), iy = Math.min(a.b, b.b) - Math.max(a.t, b.t);
      if (ix <= 3 || iy <= 3 || inside(a, b) || inside(b, a)) continue;
      if (out.length < 40) out.push([d.dataset.name, a.n, b.n, Math.round(ix), Math.round(iy)]);
    }
  });
  return JSON.stringify({ W: W, H: H, o: out });
})()
