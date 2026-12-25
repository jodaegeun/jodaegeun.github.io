/* Three small figures for the research page, computed on the fly. */
(() => {
  const PLUS = "var(--plus)", MINUS = "var(--minus)";
  const path = pts => "M" + pts.map(p => p[0].toFixed(1) + " " + p[1].toFixed(1)).join("L") + "Z";
  const axes = (x, y, r = 180, top = -172) => `<path class="axis" d="M-185 0H185M0 185V-185"/><text x="${r}" y="20" text-anchor="end">${x}</text><text x="10" y="${top}">${y}</text>`;
  const sub = (a, b) => `<tspan>${a}</tspan><tspan class="sub" dy="5">${b}</tspan>`;

  const draw = {
    /* Radial p-orbitals on a Fermi circle. A field admixes the tangential
       orbital with a phase of i, in proportion to E·sin θ; the outline is the
       probability density of cos φ + i·a·sin φ. */
    texture(E) {
      let s = axes(sub("k", "x"), sub("k", "y"));
      s += `<circle class="guide" r="128"/>`;
      for (let i = 0; i < 16; i++) {
        const th = (i + 0.5) * Math.PI / 8, a = E * Math.sin(th), m = Math.abs(a), pts = [];
        for (let j = 0; j < 72; j++) {
          const f = j * Math.PI / 36, r = 25 * (Math.cos(f) ** 2 + a * a * Math.sin(f) ** 2) + 0.5;
          pts.push([128 * Math.cos(th) + r * Math.cos(f + th), -128 * Math.sin(th) - r * Math.sin(f + th)]);
        }
        const mix = Math.round(Math.min(1, m * 1.5) * 100);
        s += `<path d="${path(pts)}" fill="color-mix(in srgb, ${a > 0 ? PLUS : MINUS} ${mix}%, var(--neutral))"/>`;
      }
      return s;
    },
    /* ε = −2t(cos kx + cos ky) ∓ 2J(cos kx − cos ky), solved for ε = E_F along rays. */
    altermagnet(v) {
      const J = 0.62 * v, EF = -2.1, S = 170 / Math.PI;
      const surface = sign => {
        const pts = [];
        for (let i = 0; i < 180; i++) {
          const th = i * Math.PI / 90, c = Math.cos(th), n = Math.sin(th);
          let lo = 0, hi = Math.PI / Math.max(Math.abs(c), Math.abs(n));
          for (let k = 0; k < 30; k++) {
            const m = (lo + hi) / 2, x = Math.cos(m * c), y = Math.cos(m * n);
            (-2 * (x + y) - sign * 2 * J * (x - y) < EF) ? lo = m : hi = m;
          }
          pts.push([lo * c * S, -lo * n * S]);
        }
        return path(pts);
      };
      return axes(sub("k", "x"), sub("k", "y"), 163, -148) + `<rect class="guide" x="-170" y="-170" width="340" height="340"/>` +
        `<path class="surface" d="${surface(1)}" style="stroke:${PLUS};fill:${PLUS}"/>` +
        `<path class="surface" d="${surface(-1)}" style="stroke:${MINUS};fill:${MINUS}"/>` +
        `<g class="key"><path d="M-160 156h22" style="stroke:${PLUS}"/><text x="-131" y="161">spin up</text><path d="M66 156h22" style="stroke:${MINUS}"/><text x="95" y="161">spin down</text></g>`;
    },
    /* cos(ℓθ)/r^ℓ = const, i.e. r = R·cos(ℓθ)^(1/ℓ). */
    multipole(l) {
      let s = "";
      const radii = l === 1 ? [40, 68, 100, 138, 184] : [44, 74, 108, 146, 188];
      for (let k = 0; k < 2 * l; k++) {
        const mid = k * Math.PI / l, color = k % 2 ? MINUS : PLUS;
        for (const R of radii) {
          const pts = [];
          for (let i = 0; i <= 60; i++) {
            const d = (i / 60 - 0.5) * Math.PI / l, r = R * Math.pow(Math.max(0, Math.cos(l * d)), 1 / l);
            pts.push([r * Math.cos(mid + d), -r * Math.sin(mid + d)]);
          }
          s += `<path class="line" d="${path(pts)}" style="stroke:${color};fill:${color}"/>`;
        }
      }
      return s;
    }
  };

  for (const fig of document.querySelectorAll("[data-figure]")) {
    const svg = fig.querySelector("svg");
    const update = () => { svg.innerHTML = draw[fig.dataset.figure](+(fig.querySelector("input:checked") || fig.querySelector("input")).value); };
    fig.addEventListener("input", update);
    update();
  }
})();
