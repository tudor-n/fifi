// The colour themes on the phone: the five built in, and the rule that makes a whole one out of six colours (an own theme).
// Her screen has the same rule: head/main/theme.c. Classic script for the page; the Node test imports it too.
// Sets globalThis.Theme. six = ["#RRGGBB" x 6]: background, eyes, menus, buttons, accent, warnings.
// A theme's words: onBg on the background, onSurface on menus, muted and mutedS their grey ones. own = an own theme.
(() => {
  "use strict";
  // the page's own colours for the built-in ones (three of them don't follow from the six, so they stay a table)
  const builtin = {
    "system": { bg: "#000000", surface: "#1C1C1E", ink: "#F5F5F7", muted: "#8E8E93", chip: "#D1D1D6", accent: "#64A8FF", primary: "#F5F5F7", onPrimary: "#000000", caution: "#FFD60A", obstacle: "#3A3A3C", stop: "#C4251C", onStop: "#FFFFFF" },
    "fifi": { bg: "#0E1116", surface: "#1E252D", ink: "#EAF6F4", muted: "#8E979C", chip: "#C5CCD0", accent: "#2EC4B6", primary: "#2EC4B6", onPrimary: "#0E1116", caution: "#FFB547", obstacle: "#2B343E", stop: "#FF6B5B", onStop: "#0E1116" },
    "appy": { bg: "#181816", surface: "#242626", ink: "#E8E6E6", muted: "#8E8E93", chip: "#C7C5C5", accent: "#E8E6E6", primary: "#E8E6E6", onPrimary: "#181816", caution: "#FFB547", obstacle: "#3A3A38", stop: "#FF6B5B", onStop: "#181816", ok: "#2EC4B6" },
  };
  builtin["fifi-black"] = { ...builtin.fifi, bg: "#000000", onPrimary: "#000000", onStop: "#000000" };
  builtin["appy-mono"] = { ...builtin.appy, ok: "#E8E6E6", caution: "#F0808A", stop: "#F0808A" };
  for (const t of Object.values(builtin)) { t.ok ??= t.accent; t.onSurface = t.onBg = t.ink; t.mutedS = t.muted; }

  // whole numbers only, as in theme.c
  const rgb = h => [1, 3, 5].map(i => parseInt(h.slice(i, i + 2), 16));
  const hex = c => "#" + c.map(v => v.toString(16).padStart(2, "0")).join("").toUpperCase();
  const Y = c => (54 * c[0] + 183 * c[1] + 19 * c[2]) >> 8;                       // how light, 0..255
  const far = (a, b) => Math.abs(Y(a) - Y(b)) >= 70;                           // one can be read on the other
  const mix = (a, b, p) => a.map((v, i) => (v * (100 - p) + b[i] * p + 50) / 100 | 0);      // p percent of the way from a to b
  const text = on => Y(on) < 140 ? [255, 255, 255] : [0, 0, 0];

  const grey = (on, words) => {                                                // the quieter words on `on`
    const from = mix(on, words, 60);
    let c = from;
    for (let p = 10; !far(c, on); p += 10) c = mix(from, text(on), p);          // ends: at 100 it's far enough
    return c;
  };

  function make(six) {
    const [bg, eye, surface, primary, accent, caution] = six.map(rgb);
    const onSurface = far(eye, surface) ? eye : text(surface);
    // a slider's fill: a little towards the eyes; when the menus' words couldn't be read on that, away from them instead
    let obstacle = mix(surface, eye, 14);
    if (!far(obstacle, onSurface)) obstacle = mix(surface, Y(onSurface) < Y(surface) ? [255, 255, 255] : [0, 0, 0], 14);
    const c = { bg, surface, ink: eye, muted: grey(bg, eye), chip: mix(bg, eye, 80), accent, primary, onPrimary: text(primary), caution,
      obstacle, ok: accent, onSurface, onBg: far(eye, bg) ? eye : text(bg), mutedS: grey(surface, onSurface) };
    return { ...Object.fromEntries(Object.entries(c).map(([k, v]) => [k, hex(v)])), stop: "#C4251C", onStop: "#FFFFFF", own: true };   // Stop keeps its red
  }
  // a coloured word (ok, caution, accent) on the colour `on`, in theme t: c, or in an own theme black or white
  // when c couldn't be read there. As theme_word() in theme.c, which has the theme in TH.
  const word = (c, on, t) => {
    if (!t) throw new Error("Theme.word: which theme?");
    return !t.own || far(rgb(c), rgb(on)) ? c : hex(text(rgb(on)));
  };
  const dimEyes = six => Math.abs(Y(rgb(six[1])) - Y(rgb(six[0]))) < 60;
  // where a new theme starts from: her screen's colours (her accent is what the page calls ok)
  const six = id => { const t = builtin[id] || builtin.appy; return [t.bg, t.ink, t.surface, t.primary, t.ok, t.caution]; };

  globalThis.Theme = { builtin, make, word, dimEyes, six };
})();
