// The landing page: the storm behind the first screen, and the capability demo.
//
// The storm is the "coarse-ink storm" of Blood's own home page, ported from site/requiem in
// https://github.com/anomalyco/blood: its fog, rain, lightning and stipple. Changed: Ichor's gold and
// blood, a light sheet, Ichor's drop, a calmer flash, and a place for the text.
// Blood: MIT License, Copyright (c) 2026 Anomaly. The license text is in NOTICE.md of the repository.
(() => {
  const COMMON = `#version 300 es
precision highp float;
precision highp int;
uniform vec2 u_size;    // canvas pixels
uniform float u_scale;  // canvas pixels in a CSS pixel
uniform float u_time;
uniform float u_wind;
uniform vec4 u_drop;    // centre, radius, height of the tip
uniform vec3 u_flash;   // strength, centre
uniform float u_side;   // 1: the text is at the left. 0: it is at the top.
uniform vec3 GROUND, FOG_D, FOG, FAR, LINE, HOT, RIM, GOLD, GOLD_LIT, BLOOD;
const float TAU = 6.2831853;

uint hashu(vec2 p) {
  uint n = (uint(int(p.x)) * 1597334677u) ^ (uint(int(p.y)) * 3812015801u);
  n = (n ^ (n >> 15u)) * 2246822519u;
  n = (n ^ (n >> 13u)) * 3266489917u;
  return n ^ (n >> 16u);
}
float hash1(vec2 p) { return float(hashu(p) >> 8u) * (1.0 / 16777216.0); }
vec2 hashg(vec2 p) {
  uint n = hashu(p);
  return vec2(float(n & 65535u), float(n >> 16u)) * (2.0 / 65535.0) - 1.0;
}

// Value noise, 0..1: streaks, shimmer, paper fibre.
float vn(vec2 p) {
  vec2 i = floor(p);
  vec2 f = p - i;
  vec2 w = f * f * (3.0 - 2.0 * f);
  float a = hash1(i);
  float b = hash1(i + vec2(1.0, 0.0));
  float c = hash1(i + vec2(0.0, 1.0));
  float d = hash1(i + vec2(1.0, 1.0));
  return a + (b - a) * w.x + (c - a) * w.y + (a - b - c + d) * w.x * w.y;
}

// Gradient noise with its analytic gradient: (value about -1..1, d/dx, d/dy).
vec3 gnd(vec2 p) {
  vec2 i = floor(p);
  vec2 f = p - i;
  vec2 w = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
  vec2 dw = 30.0 * f * f * (f * (f - 2.0) + 1.0);
  vec2 ga = hashg(i);
  vec2 gb = hashg(i + vec2(1.0, 0.0));
  vec2 gc = hashg(i + vec2(0.0, 1.0));
  vec2 gd = hashg(i + vec2(1.0, 1.0));
  float va = dot(ga, f);
  float vb = dot(gb, f - vec2(1.0, 0.0));
  float vc = dot(gc, f - vec2(0.0, 1.0));
  float vd = dot(gd, f - vec2(1.0, 1.0));
  float k = va - vb - vc + vd;
  float v = va + w.x * (vb - va) + w.y * (vc - va) + w.x * w.y * k;
  vec2 d = ga + w.x * (gb - ga) + w.y * (gc - ga) + w.x * w.y * (ga - gb - gc + gd) + dw * (w.yx * k + vec2(vb, vc) - va);
  return vec3(v, d);
}
float gn(vec2 p) {
  vec2 i = floor(p);
  vec2 f = p - i;
  vec2 w = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
  float va = dot(hashg(i), f);
  float vb = dot(hashg(i + vec2(1.0, 0.0)), f - vec2(1.0, 0.0));
  float vc = dot(hashg(i + vec2(0.0, 1.0)), f - vec2(0.0, 1.0));
  float vd = dot(hashg(i + vec2(1.0, 1.0)), f - vec2(1.0, 1.0));
  return va + w.x * (vb - va) + w.y * (vc - va) + w.x * w.y * (va - vb - vc + vd);
}

// Five octaves, about 0..1 around 0.5.
float fbm(vec2 p) {
  vec2 q = p;
  float a = 0.5;
  float s = 0.0;
  for (int i = 0; i < 5; i++) {
    s += a * gn(q);
    q = vec2(0.8 * q.x - 0.6 * q.y, 0.6 * q.x + 0.8 * q.y) * 2.03 + vec2(11.7, 5.3);
    a *= 0.5;
  }
  return 0.5 + 0.95 * s;
}
// Three octaves with the gradient carried through each octave's turn: (value, d/dx, d/dy).
vec3 fbmd(vec2 p) {
  vec2 q = p;
  float a = 0.5;
  float s = 0.0;
  vec2 g = vec2(0.0);
  vec2 j0 = vec2(1.0, 0.0);
  vec2 j1 = vec2(0.0, 1.0);
  for (int i = 0; i < 3; i++) {
    vec3 n = gnd(q);
    s += a * n.x;
    g += a * vec2(j0.x * n.y + j1.x * n.z, j0.y * n.y + j1.y * n.z);
    q = vec2(0.8 * q.x - 0.6 * q.y, 0.6 * q.x + 0.8 * q.y) * 2.03 + vec2(11.7, 5.3);
    vec2 t0 = 2.03 * (0.8 * j0 - 0.6 * j1);
    vec2 t1 = 2.03 * (0.6 * j0 + 0.8 * j1);
    j0 = t0;
    j1 = t1;
    a *= 0.5;
  }
  return vec3(s, g);
}

// The two screens: an 8×8 ordered matrix and the interleaved-gradient stipple BenchCharts prints with.
float bayer2(vec2 a) { vec2 b = floor(a); return fract(b.x * 0.5 + b.y * b.y * 0.75); }
float bayer4(vec2 a) { return bayer2(a * 0.5) * 0.25 + bayer2(a); }
float bayer8(vec2 a) { return bayer4(a * 0.5) * 0.25 + bayer2(a); }
float ign(vec2 c) { return fract(52.9829189 * fract(0.06711056 * c.x + 0.00583715 * c.y)); }
// Ink or no ink.
float inkOn(float cov, float th) { return step(th + 0.004, cov); }
vec4 lay(vec4 acc, vec3 col, float k) { return mix(acc, vec4(col, 1.0), clamp(k, 0.0, 1.0)); }

float sdDrop(vec2 q) {
  float r1 = u_drop.z, r2 = 1.4, h = max(u_drop.w, 1.0);
  float px = abs(q.x), py = -q.y, b = (r1 - r2) / h, a = sqrt(max(1.0 - b * b, 0.0));
  float k = px * (-b) + py * a;
  if (k < 0.0) return length(vec2(px, py)) - r1;
  if (k > a * h) return length(vec2(px, py - h)) - r2;
  return px * a + py * b - r1;
}
// How much ink may lie here: none under the text, all of it elsewhere.
float room(vec2 p) {
  vec2 at = p * u_scale / u_size;
  float k = mix(smoothstep(0.5, 0.66, at.y), smoothstep(0.34, 0.6, at.x), u_side);
  return k * smoothstep(0.0, 0.16, at.y + 0.03);
}`;

  const FIELD_VS = `#version 300 es
void main() { vec2 q = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2); gl_Position = vec4(q * 2.0 - 1.0, 0.0, 1.0); }`;

  const FIELD_FS = COMMON + `
uniform vec2 u_ring;    // radius, strength
out vec4 color;
void main() {
  vec2 p = vec2(gl_FragCoord.x, u_size.y - gl_FragCoord.y) / u_scale;
  vec2 view = u_size / u_scale, cell = floor(vec2(gl_FragCoord.x, u_size.y - gl_FragCoord.y));
  float by = bayer8(cell), ig = ign(cell), ig2 = fract(ig + 0.417), t = u_time, open = room(p);
  vec2 rel = p - u_drop.xy;
  float sd = sdDrop(rel);
  vec4 acc = vec4(GROUND, 1.0);

  // The fog: a slow bank of murk, billowed by its own curl, heaviest overhead.
  vec2 q = p / 640.0 + vec2(u_wind * 0.9 + 0.12, 0.2) * (t * 0.055);
  vec3 w1 = fbmd(q * 1.1 + vec2(0.0, t * 0.012));
  vec2 qq = q + 0.36 * vec2(w1.z, -w1.y);
  float n = fbm(qq * 1.65);
  float overhead = 1.0 - smoothstep(0.0, 0.85, p.y / view.y - 0.42 * (1.0 - u_side));
  float d = smoothstep(0.43, 0.8, n + 0.13 * overhead - 0.02);
  d *= open * (1.0 - smoothstep(0.86, 1.0, p.y / view.y));
  acc = lay(acc, FOG_D, inkOn(d * 1.1, by));
  acc = lay(acc, FOG, inkOn(d * 0.72, by));

  // Far rain, as the veil it is at that distance: hair-thin streaks along the fall.
  vec2 fall = normalize(vec2(u_wind, 1.0));
  float along = dot(p, fall), across = p.x * fall.y - p.y * fall.x;
  float v1 = vn(vec2(across * 0.52, (along - t * 1350.0) / 210.0));
  float v2 = vn(vec2(across * 0.31 + 40.0, (along - t * 900.0) / 150.0 + 7.0));
  float veil = (smoothstep(0.83, 0.98, v1) + 0.7 * smoothstep(0.86, 0.99, v2)) * 0.62 * open;
  acc = lay(acc, FAR, inkOn(veil, ig));

  // The flash: a backlight behind the weather. Thin cloud passes it, thick cloud blocks it.
  float fl = u_flash.x, fd = length((p - u_flash.yz) * vec2(1.0, 1.3));
  float L = fl * exp(-fd / (max(view.x, 700.0) * 0.4)) * open;
  float rim = smoothstep(0.02, 0.26, d) * (1.0 - smoothstep(0.26, 0.7, d));
  acc = lay(acc, RIM, inkOn(L * (0.03 + 0.72 * rim + 0.5 * veil), ig));
  float burst = fl * exp(-fd / (45.0 + 80.0 * fl)) * open;
  acc = lay(acc, LINE, inkOn(burst * 0.95, fract(ig + 0.29)));
  acc = lay(acc, HOT, inkOn(burst * burst * 0.6, fract(ig + 0.71)));

  // A wavefront off the drop: one razor line, breaking into stipple as it runs out.
  float dr = abs(sd - u_ring.x);
  float wake = exp(-dr / 30.0) * step(sd, u_ring.x) * 0.36 * u_ring.y;
  acc = lay(acc, LINE, max((1.0 - smoothstep(0.4, 1.3, dr)) * inkOn(u_ring.y * 1.2, ig2), inkOn(wake, ig)) * inkOn(open, by) * step(0.01, u_ring.y));

  // Motes that hang in the air.
  float hp = hash1(cell), tw = 0.5 + 0.5 * sin(t * (0.5 + 1.7 * hash1(cell + vec2(7.0, 3.0))) + hp * 40.0);
  acc = lay(acc, HOT, step(0.9995, hp) * step(0.45, tw) * step(0.5, open));

  // The drop is the light: a stippled halo off its silhouette, then ichor over blood, as in the mark.
  float beat = 0.5 + 0.5 * sin(t * 1.3);
  float halo = exp(-max(sd, 0.0) / (u_drop.z * (0.3 + 0.08 * beat + 0.25 * fl))) * (0.44 + 0.1 * beat + 0.3 * fl);
  acc = lay(acc, LINE, inkOn(halo, ig2));
  vec2 u = rel / u_drop.z;
  float swell = 0.13 * sin(u.x * 3.1 + t * 0.9) + 0.035 * sin(u.x * 7.0 - t * 1.7);
  float under = smoothstep(-0.012, 0.012, u.y - 0.02 - swell);
  float lit = clamp(0.62 - 0.5 * u.x - 0.3 * u.y + 0.25 * fl, 0.0, 1.0);
  vec3 ichor = mix(mix(GOLD * 0.72, GOLD, inkOn(lit * 1.35, by)), GOLD_LIT, inkOn((lit - 0.55) * 1.7, by));
  float deep = clamp(1.05 - 0.45 * u.x - 0.75 * u.y + 0.2 * fl, 0.0, 1.0);
  vec3 body = mix(ichor, mix(BLOOD * 0.55, BLOOD, inkOn(deep, by)), under);
  body = mix(body, GOLD_LIT, 1.0 - smoothstep(0.012, 0.03, abs(u.y - 0.02 - swell)));
  float glint = length((u - vec2(-0.44, -0.3)) * mat2(0.86, 0.5, -0.5, 0.86) * vec2(2.1, 1.0));
  body = mix(body, vec3(1.0, 0.97, 0.88), 1.0 - smoothstep(0.17, 0.2, glint));
  color = lay(acc, body, 1.0 - smoothstep(-0.5, 0.5, sd));
}`;

  const MARK_VS = `#version 300 es
precision highp float;
uniform vec2 u_size;
uniform float u_scale;
layout(location = 0) in vec4 a;  // from, to
layout(location = 1) in vec4 b;  // width, kind (0 rain, 1 lightning), tone, core
out vec2 v_at;
out vec4 v_mark;
out float v_len;
void main() {
  vec2 corner = vec2(gl_VertexID & 1, (gl_VertexID >> 1) & 1), axis = a.zw - a.xy;
  float len = length(axis), pad = b.x * 0.5 + 1.5;
  vec2 dir = len > 0.0001 ? axis / len : vec2(0.0, 1.0);
  v_at = vec2(mix(-pad, len + pad, corner.x), mix(-pad, pad, corner.y));
  vec2 css = a.xy + dir * v_at.x + vec2(-dir.y, dir.x) * v_at.y;
  gl_Position = vec4(css.x * u_scale / u_size.x * 2.0 - 1.0, 1.0 - css.y * u_scale / u_size.y * 2.0, 0.0, 1.0);
  v_mark = b;
  v_len = len;
}`;

  const MARK_FS = COMMON + `
in vec2 v_at;
in vec4 v_mark;
in float v_len;
out vec4 color;
void main() {
  vec2 p = vec2(gl_FragCoord.x, u_size.y - gl_FragCoord.y) / u_scale;
  // The weather is behind the drop.
  if (sdDrop(p - u_drop.xy) < 1.0) discard;
  float ig = ign(floor(gl_FragCoord.xy)), open = room(p), w = v_mark.x, tone = v_mark.z, a;
  float dist = length(vec2(v_at.x - clamp(v_at.x, 0.0, v_len), v_at.y));
  vec3 col;
  if (v_mark.y < 0.5) {
    // A rain needle: a hard head and a shutter's worth of tail that thins into stipple.
    float L = u_flash.x * exp(-length(p - u_flash.yz) / 900.0);
    float line = 1.0 - smoothstep(w * 0.5 - 0.3, w * 0.5 + 0.4, dist), head = step(v_len - 1.7, v_at.x);
    float cov = pow(clamp(v_at.x / max(v_len, 0.001), 0.0, 1.0), 1.9), near = step(0.5, tone);
    cov = cov * (tone < 0.5 ? 0.95 : tone < 1.5 ? 0.72 : 1.05) + L * 0.3;
    col = mix(mix(FAR, LINE, max(near, inkOn(L * 1.5, fract(ig + 0.37)))), HOT, head * near);
    a = line * max(inkOn(cov * open, ig), head * near * step(0.5, open));
  } else {
    // Lightning: a hard core, and off it a tight corona that is only stipple.
    float edge = dist - v_mark.w * 0.5;
    float core = (1.0 - smoothstep(-0.35, 0.35, edge)) * inkOn(min(tone * 2.4, 1.0) * open, fract(ig + 0.23));
    float cor = exp(-max(edge, 0.0) / (w * 0.15)) * tone * open, plasma = inkOn(cor * 0.85, ig) * step(0.0, edge);
    col = mix(LINE, HOT, max(core * step(0.35, tone), plasma * inkOn(cor * cor * 0.7, fract(ig + 0.61))));
    a = max(core, plasma);
  }
  color = vec4(col * a, a);
}`;

  const rgb = (hex) => [1, 3, 5].map((i) => parseInt(hex.slice(i, i + 2), 16) / 255);
  const DROP = { GOLD: '#e0ab2f', GOLD_LIT: '#f7d774', BLOOD: '#c9303c' };
  // Dark: gold rain out of blood clouds. Light: blood rain out of golden clouds.
  const INKS = {
    dark: { FOG_D: '#220a0d', FOG: '#4a1018', FAR: '#6b4a12', LINE: '#e0ab2f', HOT: '#fff0bd', RIM: '#c9303c', ...DROP },
    light: { FOG_D: '#f6e7bf', FOG: '#edcb74', FAR: '#dfae9a', LINE: '#b8202f', HOT: '#6e0f1b', RIM: '#e0912f', ...DROP },
  };
  const FLOATS = 8, RAIN = 360, RUNS = 280;
  const WIND = 0.16;
  const NARROW = '(max-width: 46rem), (max-aspect-ratio: 23/20)';

  function build(gl, vs, fs) {
    const program = gl.createProgram();
    for (const [kind, text] of [[gl.VERTEX_SHADER, vs], [gl.FRAGMENT_SHADER, fs]]) {
      const shader = gl.createShader(kind);
      gl.shaderSource(shader, text);
      gl.compileShader(shader);
      if (!gl.getShaderParameter(shader, gl.COMPILE_STATUS)) console.warn('storm:', gl.getShaderInfoLog(shader));
      gl.attachShader(program, shader);
    }
    gl.linkProgram(program);
    if (!gl.getProgramParameter(program, gl.LINK_STATUS)) return null;
    const at = {};
    return { program, at: (name) => (at[name] ??= gl.getUniformLocation(program, name)) };
  }

  // One limb of a bolt, and the limbs that fork from it.
  function limb(runs, x, y, turn, lean, count, w0, w1, stride, forks) {
    for (let k = 0; k < count && runs.length < RUNS; k++) {
      turn = lean + (turn - lean) * 0.55 + (Math.random() - 0.5) * (Math.random() < 0.22 ? 2.1 : 0.95);
      const length = stride * (0.45 + Math.random() * 1.1), w = w0 + (w1 - w0) * (k / Math.max(1, count - 1));
      const nx = x + Math.sin(turn) * length, ny = y + Math.cos(turn) * length;
      runs.push([x, y, nx, ny, w]);
      x = nx; y = ny;
      if (!forks || k < 2 || k + 3 >= count || Math.random() > 0.31) continue;
      forks--;
      const side = turn >= lean ? 1 : -1;
      limb(runs, x, y, turn + side * 0.5, lean + side * (0.55 + Math.random() * 0.5), 5 + Math.floor(Math.random() * 10), w * 0.62, 0.55, stride * 0.62, forks > 3 ? 1 : 0);
    }
  }

  function storm(canvas) {
    const gl = canvas.getContext('webgl2', { alpha: false, antialias: false });
    if (!gl) return; // The gradient under the canvas stays.
    const field = build(gl, FIELD_VS, FIELD_FS), marks = field && build(gl, MARK_VS, MARK_FS);
    if (!marks) return;
    const data = new Float32Array((RAIN + RUNS) * FLOATS);
    gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer());
    gl.bufferData(gl.ARRAY_BUFFER, data.byteLength, gl.DYNAMIC_DRAW);
    for (const i of [0, 1]) {
      gl.enableVertexAttribArray(i);
      gl.vertexAttribPointer(i, 4, gl.FLOAT, false, FLOATS * 4, i * 16);
      gl.vertexAttribDivisor(i, 1);
    }
    gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);

    const still = matchMedia('(prefers-reduced-motion: reduce)');
    const scheme = matchMedia('(prefers-color-scheme: dark)');
    const narrow = matchMedia(NARROW);
    const needles = Array.from({ length: RAIN }, () => {
      const pick = Math.random(), layer = pick < 0.45 ? 0 : pick < 0.8 ? 1 : 2;
      const speed = (1150 + Math.random() * 700) * [0.62, 0.88, 1.1][layer];
      return { layer, speed, at: Math.random(), seed: Math.random(), length: speed * [0.02, 0.027, 0.036][layer], width: [0.75, 1, 1.35][layer] * (0.85 + Math.random() * 0.2) };
    });
    let w = 1, h = 1, scale = 1, clock = 40, last = 0, seen = true, request = 0;
    let runs = [], struck = -9, next = 42, flash = [0, 0];

    function strike() {
      const side = !narrow.matches, x = w * (side ? 0.5 + Math.random() * 0.45 : 0.1 + Math.random() * 0.8), y = side ? -20 : h * 0.52;
      const lean = (Math.random() - 0.5) * 0.5;
      runs = [];
      limb(runs, x, y, lean, lean, Math.round((h - y) * (0.55 + Math.random() * 0.3) / 23), 2.8, 1.4, 30, 6);
      struck = clock;
      flash = [x, side ? h * 0.13 : h * 0.6];
      next = clock + 5 + Math.random() * 5;
    }
    function theme() {
      const ground = getComputedStyle(canvas.parentElement).backgroundColor.match(/[\d.]+/g).slice(0, 3).map((n) => n / 255);
      const inks = INKS[ground[0] < 0.5 ? 'dark' : 'light'];
      for (const { program, at } of [field, marks]) {
        gl.useProgram(program);
        gl.uniform3fv(at('GROUND'), ground);
        for (const name in inks) gl.uniform3fv(at(name), rgb(inks[name]));
      }
    }
    function put(n, x0, y0, x1, y1, width, kind, tone, core) {
      data.set([x0, y0, x1, y1, width, kind, tone, core], n * FLOATS);
      return n + 1;
    }
    function draw() {
      const side = !narrow.matches, age = clock - struck;
      // One swell of light that dies away. The original flickers, which is too much for a page you only read.
      const light = age < 0 ? 0 : Math.min(1, age / 0.06) * Math.exp(-Math.max(0, age - 0.06) / 0.38);
      const r = side ? Math.min(w * 0.095, h * 0.15) : Math.min(w * 0.17, h * 0.1);
      const spread = Math.min(1, Math.max(0, age / 2.6));
      let n = 0;
      const count = Math.round(RAIN * Math.min(1, (w * h) / 1000000)), span = h * 1.3;
      for (let i = 0; i < count; i++) {
        const drop = needles[i], gone = drop.at + (clock * drop.speed) / span, lap = Math.floor(gone);
        const y = (gone - lap) * span - h * 0.1, lane = (drop.seed + lap * 0.618034) % 1;
        const x = lane * (w + h * WIND + 80) - h * WIND - 40 + y * WIND, k = drop.length / Math.hypot(1, WIND);
        n = put(n, x - k * WIND, y - k, x, y, drop.width, 0, drop.layer, 0);
      }
      if (light > 0.02) for (const run of runs) n = put(n, ...run.slice(0, 4), 9 + 4.5 * run[4], 1, light, run[4]);
      gl.bufferSubData(gl.ARRAY_BUFFER, 0, data, 0, n * FLOATS);
      for (const { program, at } of [field, marks]) {
        gl.useProgram(program);
        gl.uniform2f(at('u_size'), canvas.width, canvas.height);
        gl.uniform1f(at('u_scale'), scale);
        gl.uniform1f(at('u_time'), clock);
        gl.uniform1f(at('u_wind'), WIND);
        gl.uniform1f(at('u_side'), side ? 1 : 0);
        gl.uniform4f(at('u_drop'), w * (side ? 0.755 : 0.5), h * (side ? 0.57 : 0.83), r, r * 1.8);
        gl.uniform3f(at('u_flash'), light * 0.8, ...flash);
        if (program === field.program) {
          gl.uniform2f(at('u_ring'), 6 + Math.hypot(w, h) * 0.55 * (1 - (1 - spread) ** 3), age < 0 ? 0 : 0.8 * (1 - spread) ** 1.3);
          gl.disable(gl.BLEND);
          gl.drawArrays(gl.TRIANGLES, 0, 3);
        } else {
          gl.enable(gl.BLEND);
          gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, n);
        }
      }
      canvas.dataset.on = '';
    }
    function resize() {
      w = Math.max(1, canvas.clientWidth);
      h = Math.max(1, canvas.clientHeight);
      // Each dot of the stipple is a whole number of screen pixels, so that it stays an even screen.
      const dense = devicePixelRatio || 1;
      let dot = Math.max(1, Math.round(dense));
      while (w * h * (dense / dot) ** 2 > 2600000) dot++;
      scale = dense / dot;
      canvas.width = Math.round(w * scale);
      canvas.height = Math.round(h * scale);
      gl.viewport(0, 0, canvas.width, canvas.height);
      if (still.matches) { strike(); clock = struck + 0.12; }
      draw();
    }
    function frame(now) {
      request = 0;
      if (!canvas.isConnected || gl.isContextLost()) return;
      if (now - last > 14) {
        clock += Math.min(now - last, 50) / 1000;
        last = now;
        if (clock > next) strike();
        draw();
      }
      play();
    }
    function play() {
      if (!request && seen && !still.matches && !document.hidden) request = requestAnimationFrame(frame);
    }
    const again = () => { if (!canvas.isConnected) return; theme(); draw(); play(); };
    theme();
    new ResizeObserver(resize).observe(canvas);
    new IntersectionObserver(([e]) => { seen = e.isIntersecting; play(); }).observe(canvas);
    new MutationObserver(again).observe(document.documentElement, { attributes: true, attributeFilter: ['data-theme', 'style', 'class'] });
    scheme.addEventListener('change', again);
    still.addEventListener('change', play);
    document.addEventListener('visibilitychange', play);
    play();
  }

  // Says what `App.invoke` of packages/core/app.blood would say.
  function demo(root) {
    const said = root.querySelector('output');
    root.addEventListener('click', (e) => {
      const button = e.target.closest('button[data-command]');
      if (!button) return;
      const permission = 'allow-' + button.dataset.command;
      const ok = root.querySelector(`input[value="${permission}"]`).checked;
      said.textContent = ok ? button.dataset.answer : `window main does not have the permission ${permission}`;
      said.dataset.ok = ok;
    });
  }

  for (const canvas of document.querySelectorAll('.ic-ink:not([data-ready])')) { canvas.dataset.ready = ''; storm(canvas); }
  for (const root of document.querySelectorAll('.ic-demo:not([data-ready])')) { root.dataset.ready = ''; demo(root); }
})();
