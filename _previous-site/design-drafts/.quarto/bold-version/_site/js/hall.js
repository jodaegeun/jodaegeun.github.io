/* Orbital Hall effect in a thin film, drawn as a cartoon.
   Each electron is a p-orbital state px ± i·py. The real part of such a state
   is a two-lobed orbital that rotates: counterclockwise for +, clockwise for −.
   A field E along the film drives the electrons along x and deflects + and −
   to opposite edges. Orbital relaxation flips states at random, so the
   accumulation at the edges reaches a steady value. */
(() => {
  const canvas = document.getElementById("hall");
  if (!canvas) return;
  const ctx = canvas.getContext("2d");
  const slider = document.getElementById("field");
  const button = document.getElementById("hall-pause");
  const still = matchMedia("(prefers-reduced-motion: reduce)");

  const SPACING = 47, R = 15;           // mean distance and lobe length, px
  const DRIFT = 46, DEFLECT = 44;       // px/s at full field
  const FLIP = 0.07, SPIN = 1.9;        // flips per second, rad/s
  const COLORS = { plus: "#ffb3a3", minus: "#8fd3f2" };

  let W = 0, H = 0, dpr = 1, electrons = [], sprites = {};
  let field = 0, target = +slider.value, playing = !still.matches, visible = true, raf = 0, last = 0;

  function sprite(color) {
    const c = document.createElement("canvas"), s = R * 2 + 4;
    c.width = c.height = s * dpr;
    const g = c.getContext("2d");
    g.scale(dpr, dpr); g.translate(s / 2, s / 2);
    for (const sign of [1, -1]) {
      g.beginPath();
      for (let i = 0; i <= 40; i++) {   // |cos φ| envelope of a p orbital
        const a = -Math.PI / 2 + Math.PI * i / 40, r = R * Math.cos(a);
        g.lineTo(sign * r * Math.cos(a), r * Math.sin(a) * 1.1);
      }
      g.closePath();
      if (sign > 0) { g.fillStyle = color; g.fill(); }
      g.strokeStyle = color; g.lineWidth = 1.3; g.stroke();
    }
    return c;
  }

  function resize() {
    const w = canvas.clientWidth, h = canvas.clientHeight;
    if (!w || (w === W && h === H)) return;
    W = w; H = h; dpr = Math.min(devicePixelRatio || 1, 2);
    canvas.width = W * dpr; canvas.height = H * dpr;
    sprites = { plus: sprite(COLORS.plus), minus: sprite(COLORS.minus) };
    const n = Math.min(420, Math.round(W * H / SPACING ** 2));
    electrons = Array.from({ length: n }, (_, i) => {
      const l = i % 2 ? 1 : -1;
      return { x: Math.random() * W, y: R + Math.random() * (H - 2 * R), vx: 0, vy: 0, a: Math.random() * 6.28, L: l, l };
    });
    for (let i = 0; i < 120; i++) step(1 / 30);
    if (!playing) settle();
    draw();
  }

  function step(dt) {
    field += (target - field) * Math.min(1, dt * 2.5);
    const n = electrons.length, d0 = SPACING * 0.86;
    for (let i = 0; i < n; i++) {
      const p = electrons[i];
      for (let j = i + 1; j < n; j++) { // short-range repulsion keeps orbitals apart
        const q = electrons[j];
        const dy = p.y - q.y; if (dy > d0 || dy < -d0) continue;
        let dx = p.x - q.x; if (dx > W / 2) dx -= W; else if (dx < -W / 2) dx += W;
        const d2 = dx * dx + dy * dy; if (d2 > d0 * d0 || d2 < 1e-6) continue;
        const d = Math.sqrt(d2), f = 190 * (1 - d / d0) / d * dt;
        p.vx += dx * f; p.vy += dy * f; q.vx -= dx * f; q.vy -= dy * f;
      }
    }
    const damp = Math.exp(-dt * 3), kick = 60 * Math.sqrt(dt);
    for (const p of electrons) {
      if (Math.random() < FLIP * dt) p.L = -p.L;
      p.l += (p.L - p.l) * Math.min(1, dt * 1.6);
      p.vx = p.vx * damp + (Math.random() - 0.5) * kick;
      p.vy = p.vy * damp + (Math.random() - 0.5) * kick;
      p.x += (p.vx - DRIFT * field) * dt;            // negative charge: opposite to E
      p.y += (p.vy - DEFLECT * field * p.l) * dt;
      p.y = Math.max(R + 3, Math.min(H - R - 3, p.y));
      if (p.x < -R) p.x += W + 2 * R; else if (p.x > W + R) p.x -= W + 2 * R;
      p.a -= SPIN * p.l * dt;                        // canvas y points down
    }
  }

  function settle() { field = target; for (let i = 0; i < 360; i++) step(1 / 30); }

  function draw() {
    ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    ctx.clearRect(0, 0, W, H);
    const s = R * 2 + 4;
    for (const p of electrons) {
      const c = Math.cos(p.a), n = Math.sin(p.a), up = (p.l + 1) / 2;
      ctx.setTransform(dpr * c, dpr * n, -dpr * n, dpr * c, dpr * p.x, dpr * p.y);
      if (up > 0.03) { ctx.globalAlpha = up; ctx.drawImage(sprites.plus, -s / 2, -s / 2, s, s); }
      if (up < 0.97) { ctx.globalAlpha = 1 - up; ctx.drawImage(sprites.minus, -s / 2, -s / 2, s, s); }
    }
    ctx.globalAlpha = 1;
  }

  function frame(t) {
    raf = 0;
    if (!playing || !visible) return;
    step(Math.max(0, Math.min(0.04, (t - last) / 1000))); last = t; draw();
    raf = requestAnimationFrame(frame);
  }
  function run() {
    button.textContent = playing ? "Pause" : "Play";
    if (playing && visible && !raf) { last = performance.now(); raf = requestAnimationFrame(frame); }
  }
  function describe() {
    const v = Math.round(Math.abs(target) * 100);
    slider.setAttribute("aria-valuetext", v ? `${v}% to the ${target > 0 ? "right" : "left"}` : "off");
  }

  slider.addEventListener("input", () => {
    target = +slider.value; describe();
    if (!playing) { settle(); draw(); }
  });
  button.addEventListener("click", () => { playing = !playing; run(); });
  new ResizeObserver(resize).observe(canvas);
  new IntersectionObserver(([e]) => { visible = e.isIntersecting; run(); }).observe(canvas);
  describe(); resize(); run();
})();
