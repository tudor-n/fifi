// The colour themes on the phone: the five built in, and the rule that makes a whole one out of six colours (an own theme).
// Her screen has the same rule: head/main/theme.c. Classic script for the page; the Node test imports it too.
// Sets globalThis.Theme. six = ["#RRGGBB" x 6]: background, eyes, menus, buttons, accent, warnings.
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
  for (const t of Object.values(builtin)) { t.ok ??= t.accent; t.onSurface = t.ink; }

  // whole numbers only, as in theme.c
  const rgb = h => [1, 3, 5].map(i => parseInt(h.slice(i, i + 2), 16));
  const hex = c => "#" + c.map(v => v.toString(16).padStart(2, "0")).join("").toUpperCase();
  const Y = c => (54 * c[0] + 183 * c[1] + 19 * c[2]) >> 8;                       // how light, 0..255
  const apart = (a, b) => Math.abs(Y(a) - Y(b));
  const mix = (a, b, p) => a.map((v, i) => (v * (100 - p) + b[i] * p + 50) / 100 | 0);      // p percent of the way from a to b
  const text = on => Y(on) < 140 ? [255, 255, 255] : [0, 0, 0];

  function make(six) {
    const [bg, eye, surface, primary, accent, caution] = six.map(rgb);
    const grey = mix(bg, eye, 60);
    let muted = grey;
    for (let p = 10; apart(muted, bg) < 70; p += 10) muted = mix(grey, text(bg), p);        // ends: at 100 it's far enough
    const c = { bg, surface, ink: eye, muted, chip: mix(bg, eye, 80), accent, primary, onPrimary: text(primary), caution,
      obstacle: mix(surface, eye, 14), ok: accent, onSurface: apart(eye, surface) < 70 ? text(surface) : eye };
    return { ...Object.fromEntries(Object.entries(c).map(([k, v]) => [k, hex(v)])), stop: "#C4251C", onStop: "#FFFFFF" };   // Stop keeps its red
  }
  const dimEyes = six => apart(rgb(six[1]), rgb(six[0])) < 60;
  // where a new theme starts from: her screen's colours (her accent is what the page calls ok)
  const six = id => { const t = builtin[id] || builtin.appy; return [t.bg, t.ink, t.surface, t.primary, t.ok, t.caution]; };

  globalThis.Theme = { builtin, make, dimEyes, six };
})();
