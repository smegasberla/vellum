/**
 * vellum_canvas.js — Thin HTML5 Canvas2D Render Backend & Input Bridge for Vellum UI
 *
 * Zero UI logic lives here: 100% of layout, styling, theming, animations, hit-testing,
 * text editing, charts, and widgets run inside compiled C99 WebAssembly.
 * This file executes the serialized Vellum command stream and forwards browser input.
 */

const SANS_STACK = "'Inter', -apple-system, BlinkMacSystemFont, 'Segoe UI', sans-serif";
const MONO_STACK = "'JetBrains Mono', ui-monospace, 'SFMono-Regular', Menlo, monospace";

const KEY_MAP = {
  Tab: 1, Enter: 2, NumpadEnter: 2, Escape: 3, Space: 4,
  Backspace: 5, Delete: 6,
  ArrowLeft: 7, ArrowRight: 8, ArrowUp: 9, ArrowDown: 10,
  Home: 11, End: 12, PageUp: 13, PageDown: 14,
  KeyA: 15, KeyC: 16, KeyK: 17, KeyV: 18, KeyX: 19, KeyY: 20, KeyZ: 21,
  F12: 22,
};

const CURSOR_MAP = [
  "default", "default", "pointer", "text",
  "ew-resize", "ns-resize", "grab", "not-allowed"
];

export async function mountVellum(canvas, wasmUrl, { theme = 0, presentFrame = null } = {}) {
  /* WebGPU presents this compatibility raster surface; Canvas2D mode draws directly to canvas. */
  const renderCanvas = presentFrame ? document.createElement("canvas") : canvas;
  const ctx = renderCanvas.getContext("2d", { alpha: false, desynchronized: false });
  const decoder = new TextDecoder("utf-8");
  const encoder = new TextEncoder();

  // Fast font specification & glyph-width cache
  const measureCache = new Map();
  let curFont = "";

  function fontSpec(fam, size, weight, italic) {
    const family = fam === 1 ? MONO_STACK : SANS_STACK;
    const style = italic ? "italic " : "";
    const px = Math.round(size * 20) / 20;
    return `${style}${weight} ${px}px ${family}`;
  }

  function setFont(spec) {
    if (curFont !== spec) {
      ctx.font = spec;
      curFont = spec;
    }
  }

  function rgbaStr(r, g, b, a) {
    return `rgba(${r | 0},${g | 0},${b | 0},${a.toFixed(4)})`;
  }

  function refractBlurImage(blurCtx, bw, bh, cardX, cardY, cardW, cardH, refractionX, refractionY) {
    if (bw < 2 || bh < 2 || cardW <= 1 || cardH <= 1 ||
        (refractionX <= 0.05 && refractionY <= 0.05)) return;
    const image = blurCtx.getImageData(0, 0, bw, bh);
    const src = image.data;
    const dst = new Uint8ClampedArray(src);
    const halfW = cardW * 0.5, halfH = cardH * 0.5;
    const xStart = Math.max(0, Math.floor(cardX));
    const yStart = Math.max(0, Math.floor(cardY));
    const xEnd = Math.min(bw, Math.ceil(cardX + cardW));
    const yEnd = Math.min(bh, Math.ceil(cardY + cardH));
    for (let y = yStart; y < yEnd; y++) {
      for (let x = xStart; x < xEnd; x++) {
        const nx = ((x + 0.5 - cardX) / halfW) - 1;
        const ny = ((y + 0.5 - cardY) / halfH) - 1;
        const radius = Math.hypot(nx, ny);
        const t = Math.max(0, Math.min(1, (radius - 0.38) / 0.62));
        const edge = t * t * (3 - 2 * t);
        const invRadius = radius > 0.001 ? 1 / radius : 0;
        const sx = Math.max(0, Math.min(bw - 1, x + nx * invRadius * refractionX * edge));
        const sy = Math.max(0, Math.min(bh - 1, y + ny * invRadius * refractionY * edge));
        const x0 = Math.floor(sx), y0 = Math.floor(sy);
        const x1 = Math.min(bw - 1, x0 + 1), y1 = Math.min(bh - 1, y0 + 1);
        const tx = sx - x0, ty = sy - y0;
        const out = (y * bw + x) * 4;
        const i00 = (y0 * bw + x0) * 4, i10 = (y0 * bw + x1) * 4;
        const i01 = (y1 * bw + x0) * 4, i11 = (y1 * bw + x1) * 4;
        for (let ch = 0; ch < 3; ch++) {
          const top = src[i00 + ch] + (src[i10 + ch] - src[i00 + ch]) * tx;
          const bot = src[i01 + ch] + (src[i11 + ch] - src[i01 + ch]) * tx;
          dst[out + ch] = top + (bot - top) * ty;
        }
      }
    }
    image.data.set(dst);
    blurCtx.putImageData(image, 0, 0);
  }

  function roundedRectPath(x, y, w, h, tl, tr, br, bl) {
    ctx.beginPath();
    if (w <= 0 || h <= 0) return;
    const maxR = Math.min(w, h) * 0.5;
    tl = Math.min(Math.max(tl, 0), maxR);
    tr = Math.min(Math.max(tr, 0), maxR);
    br = Math.min(Math.max(br, 0), maxR);
    bl = Math.min(Math.max(bl, 0), maxR);
    if (tl < 0.05 && tr < 0.05 && br < 0.05 && bl < 0.05) {
      ctx.rect(x, y, w, h);
      return;
    }
    ctx.moveTo(x + tl, y);
    ctx.lineTo(x + w - tr, y);
    ctx.arcTo(x + w, y, x + w, y + tr, tr);
    ctx.lineTo(x + w, y + h - br);
    ctx.arcTo(x + w, y + h, x + w - br, y + h, br);
    ctx.lineTo(x + bl, y + h);
    ctx.arcTo(x, y + h, x, y + h - bl, bl);
    ctx.lineTo(x, y + tl);
    ctx.arcTo(x, y, x + tl, y, tl);
    ctx.closePath();
  }

  function readGradient(s, idx, bx, by, bw, bh) {
    const gtype = s[idx++];
    if (gtype === 0) return { grad: null, idx };
    const angle = s[idx++];
    const nstops = s[idx++] | 0;
    const cx = bx + bw * 0.5;
    const cy = by + bh * 0.5;
    let grad;
    if (gtype === 1) {
      const rad = ((angle - 90) * Math.PI) / 180;
      const dx = Math.cos(rad);
      const dy = Math.sin(rad);
      const half = (Math.abs(dx) * bw + Math.abs(dy) * bh) * 0.5;
      grad = ctx.createLinearGradient(
        cx - dx * half, cy - dy * half,
        cx + dx * half, cy + dy * half
      );
    } else {
      grad = ctx.createRadialGradient(cx, cy, 0, cx, cy, Math.max(bw, bh) * 0.55);
    }
    for (let k = 0; k < nstops; k++) {
      const pos = s[idx++];
      const r = s[idx++], g = s[idx++], b = s[idx++], a = s[idx++];
      grad.addColorStop(Math.min(1, Math.max(0, pos)), rgbaStr(r, g, b, a));
    }
    return { grad, idx };
  }

  // Wait for bundled Inter & JetBrains Mono fonts so initial layout metrics are crisp
  if (document.fonts && document.fonts.ready) {
    try {
      await Promise.all([
        document.fonts.load("400 14px 'Inter'"),
        document.fonts.load("500 14px 'Inter'"),
        document.fonts.load("600 14px 'Inter'"),
        document.fonts.load("700 22px 'Inter'"),
        document.fonts.load("400 13px 'JetBrains Mono'"),
      ]);
    } catch (_) { /* Graceful fallback to system sans/mono */ }
  }

  let wasmMem = null;

  const imports = {
    env: {
      js_measure_text(ptr, len, fam, size, weight) {
        if (len === 0) return 0;
        const bytes = new Uint8Array(wasmMem.buffer, ptr, len);
        const str = decoder.decode(bytes);
        const spec = fontSpec(fam, size, weight, false);
        const key = `${spec}\0${str}`;
        const hit = measureCache.get(key);
        if (hit !== undefined) return hit;
        setFont(spec);
        const w = ctx.measureText(str).width;
        if (measureCache.size > 8192) measureCache.clear();
        measureCache.set(key, w);
        return w;
      },
      js_set_clipboard(ptr, len) {
        const str = decoder.decode(new Uint8Array(wasmMem.buffer, ptr, len));
        if (navigator.clipboard && navigator.clipboard.writeText) {
          navigator.clipboard.writeText(str).catch(() => {});
        }
      },
    },
  };

  const resp = await fetch(wasmUrl);
  const bytes = await resp.arrayBuffer();
  const { instance } = await WebAssembly.instantiate(bytes, imports);
  const ex = instance.exports;
  wasmMem = ex.memory;

  let dpr = 1;
  let logicalW = 1280;
  let logicalH = 800;

  function syncCanvasSize() {
    dpr = Math.max(1, Math.min(window.devicePixelRatio || 1, 3));
    logicalW = Math.max(320, window.innerWidth);
    logicalH = Math.max(240, window.innerHeight);
    const pw = Math.round(logicalW * dpr);
    const ph = Math.round(logicalH * dpr);
    if (canvas.width !== pw || canvas.height !== ph ||
        renderCanvas.width !== pw || renderCanvas.height !== ph) {
      canvas.width = pw;
      canvas.height = ph;
      if (renderCanvas !== canvas) {
        renderCanvas.width = pw;
        renderCanvas.height = ph;
      }
      canvas.style.width = `${logicalW}px`;
      canvas.style.height = `${logicalH}px`;
      curFont = "";
    }
  }

  syncCanvasSize();
  ex.vl_wasm_init(theme);

  // Mirror browser OS accessibility preferences into the backend-agnostic C UI context.
  const a11yQueries = [
    typeof window.matchMedia === "function" ? window.matchMedia("(prefers-contrast: more)") : null,
    typeof window.matchMedia === "function" ? window.matchMedia("(forced-colors: active)") : null,
    typeof window.matchMedia === "function" ? window.matchMedia("(prefers-reduced-motion: reduce)") : null,
  ];
  const syncAccessibilityPreferences = () => {
    if (!ex.vl_wasm_accessibility) return;
    const highContrast = !!(a11yQueries[0]?.matches || a11yQueries[1]?.matches);
    const reducedMotion = !!a11yQueries[2]?.matches;
    ex.vl_wasm_accessibility(highContrast ? 1 : 0, reducedMotion ? 1 : 0, 1.0);
  };
  syncAccessibilityPreferences();
  for (const query of a11yQueries) {
    if (!query) continue;
    if (query.addEventListener) query.addEventListener("change", syncAccessibilityPreferences);
    else if (query.addListener) query.addListener(syncAccessibilityPreferences);
  }

  // Input forwarding
  function modMask(e) {
    return (e.shiftKey ? 1 : 0) | (e.ctrlKey ? 2 : 0) |
           (e.altKey ? 4 : 0) | (e.metaKey ? 8 : 0);
  }

  canvas.addEventListener("pointermove", (e) => {
    const r = canvas.getBoundingClientRect();
    ex.vl_wasm_mouse_move(e.clientX - r.left, e.clientY - r.top);
  });

  canvas.addEventListener("pointerdown", (e) => {
    if (canvas.focus) canvas.focus({ preventScroll: true });
    if (canvas.setPointerCapture) canvas.setPointerCapture(e.pointerId);
    const r = canvas.getBoundingClientRect();
    ex.vl_wasm_mouse_move(e.clientX - r.left, e.clientY - r.top);
    const btn = e.button === 2 ? 1 : (e.button === 1 ? 2 : 0);
    ex.vl_wasm_mouse_button(btn, 1);
  });

  canvas.addEventListener("pointerup", (e) => {
    const btn = e.button === 2 ? 1 : (e.button === 1 ? 2 : 0);
    ex.vl_wasm_mouse_button(btn, 0);
  });

  canvas.addEventListener("contextmenu", (e) => e.preventDefault());

  canvas.addEventListener("wheel", (e) => {
    e.preventDefault();
    let dx = e.deltaX;
    let dy = e.deltaY;
    if (e.deltaMode === 1) { dx *= 24; dy *= 24; }
    else if (e.deltaMode === 2) { dx *= 320; dy *= 320; }
    ex.vl_wasm_scroll(dx, dy);
  }, { passive: false });

  window.addEventListener("keydown", (e) => {
    const mods = modMask(e);
    const uk = KEY_MAP[e.code] || 0;
    const cmdOrCtrl = e.ctrlKey || e.metaKey;

    // Let browser handle native paste event so we receive full clipboard text
    if (cmdOrCtrl && e.code === "KeyV") return;

    if (uk !== 0) {
      if (uk === 1 || uk === 22 || (cmdOrCtrl && uk === 17) || ex.vl_wasm_wants_keyboard()) {
        e.preventDefault();
      }
      ex.vl_wasm_key(uk, 1, mods);
    }

    if (!cmdOrCtrl && !e.altKey && e.key && e.key.length === 1) {
      const encoded = encoder.encode(e.key);
      const ptr = ex.vl_wasm_scratch_ptr();
      const cap = ex.vl_wasm_scratch_cap();
      const n = Math.min(encoded.length, cap - 1);
      new Uint8Array(wasmMem.buffer, ptr, n).set(encoded.subarray(0, n));
      ex.vl_wasm_text(n);
      if (ex.vl_wasm_wants_keyboard()) e.preventDefault();
    }
  });

  window.addEventListener("keyup", (e) => {
    const uk = KEY_MAP[e.code] || 0;
    if (uk !== 0) ex.vl_wasm_key(uk, 0, modMask(e));
  });

  window.addEventListener("paste", (e) => {
    if (!ex.vl_wasm_wants_keyboard()) return;
    const text = (e.clipboardData && e.clipboardData.getData("text/plain")) || "";
    if (!text) return;
    e.preventDefault();
    const encoded = encoder.encode(text);
    const ptr = ex.vl_wasm_scratch_ptr();
    const cap = ex.vl_wasm_scratch_cap();
    const n = Math.min(encoded.length, cap - 1);
    new Uint8Array(wasmMem.buffer, ptr, n).set(encoded.subarray(0, n));
    ex.vl_wasm_paste(n);
  });

  // Multi-touch (pinch-to-zoom, rotation, kinetic touch flick) + HTML5 File Drag-and-Drop
  function sendTouchList(list, phase) {
    if (!ex.vl_wasm_touch) return;
    const rect = canvas.getBoundingClientRect();
    for (let i = 0; i < list.length; i++) {
      const t = list[i];
      ex.vl_wasm_touch(t.identifier >>> 0, t.clientX - rect.left, t.clientY - rect.top, phase, t.force || 1.0);
    }
  }
  canvas.addEventListener("touchstart",  (e) => { e.preventDefault(); sendTouchList(e.changedTouches, 0); }, { passive: false });
  canvas.addEventListener("touchmove",   (e) => { e.preventDefault(); sendTouchList(e.changedTouches, 1); }, { passive: false });
  canvas.addEventListener("touchend",    (e) => { e.preventDefault(); sendTouchList(e.changedTouches, 2); }, { passive: false });
  canvas.addEventListener("touchcancel", (e) => { e.preventDefault(); sendTouchList(e.changedTouches, 3); }, { passive: false });

  canvas.addEventListener("dragover", (e) => {
    e.preventDefault();
    if (ex.vl_wasm_drag_hover) {
      const r = canvas.getBoundingClientRect();
      ex.vl_wasm_drag_hover(e.clientX - r.left, e.clientY - r.top, 1);
    }
  });
  canvas.addEventListener("dragleave", () => {
    if (ex.vl_wasm_drag_hover) ex.vl_wasm_drag_hover(0, 0, 0);
  });
  canvas.addEventListener("drop", (e) => {
    e.preventDefault();
    if (!ex.vl_wasm_drop_file || !e.dataTransfer) return;
    const r = canvas.getBoundingClientRect();
    const dx = e.clientX - r.left, dy = e.clientY - r.top;
    const ptr = ex.vl_wasm_scratch_ptr(), cap = ex.vl_wasm_scratch_cap();
    for (const file of e.dataTransfer.files) {
      const enc = encoder.encode(file.name);
      const n = Math.min(enc.length, cap - 1);
      new Uint8Array(wasmMem.buffer, ptr, n).set(enc.subarray(0, n));
      ex.vl_wasm_drop_file(n, dx, dy);
    }
    if (ex.vl_wasm_drag_hover) ex.vl_wasm_drag_hover(0, 0, 0);
  });

  window.addEventListener("resize", syncCanvasSize);

  const BLEND_MAP = ["source-over", "lighter", "screen", "multiply", "overlay", "lighten", "darken"];
  const imgCache = new Map();
  let blurCanvas = null, blurCtx = null;

  function applyDashStream(stream, i) {
    const dc = stream[i++] | 0;
    if (dc <= 0) { ctx.setLineDash([]); return i; }
    const off = stream[i++];
    const arr = new Array(dc);
    for (let k = 0; k < dc; k++) arr[k] = stream[i++];
    ctx.setLineDash(arr);
    ctx.lineDashOffset = off;
    return i;
  }

  function getCachedImage(memU8, id, ptr, w, h, gen) {
    let entry = imgCache.get(id);
    if (entry && entry.gen === gen && entry.w === w && entry.h === h) return entry.cv;
    const cv = document.createElement("canvas");
    cv.width = w; cv.height = h;
    const ic = cv.getContext("2d");
    const rgba = new Uint8ClampedArray(w * h * 4);
    rgba.set(memU8.subarray(ptr, ptr + w * h * 4));
    ic.putImageData(new ImageData(rgba, w, h), 0, 0);
    imgCache.set(id, { cv, gen, w, h });
    return cv;
  }

  // Command stream renderer
  function executeStream(stream, len) {
    ctx.save();
    ctx.scale(dpr, dpr);
    ctx.textBaseline = "middle";
    curFont = "";

    let clipDepth = 0;
    let i = 0;
    const memU8 = new Uint8Array(wasmMem.buffer);

    while (i < len) {
      const op = stream[i++] | 0;
      switch (op) {
        case 1: { // CLIP_PUSH
          const x = stream[i++], y = stream[i++], w = stream[i++], h = stream[i++];
          const tl = stream[i++], tr = stream[i++], br = stream[i++], bl = stream[i++];
          ctx.save();
          roundedRectPath(x, y, w, h, tl, tr, br, bl);
          ctx.clip();
          clipDepth++;
          curFont = "";
          break;
        }
        case 2: { // CLIP_POP
          if (clipDepth > 0) {
            ctx.restore();
            clipDepth--;
            curFont = "";
          }
          break;
        }
        case 3: { // SHADOW (true CSS box-shadow + zero-blur spread focus ring)
          const x = stream[i++], y = stream[i++], w = stream[i++], h = stream[i++];
          const tl = stream[i++], tr = stream[i++], br = stream[i++], bl = stream[i++];
          const r = stream[i++], g = stream[i++], b = stream[i++], a = stream[i++];
          const ox = stream[i++], oy = stream[i++], blur = stream[i++], spread = stream[i++];

          const sx = x - spread, sy = y - spread;
          const sw = w + spread * 2, sh = h + spread * 2;
          if (sw <= 0 || sh <= 0 || a <= 0.001) break;
          const srad = Math.max(0, spread);

          if (blur <= 0.5) {
            roundedRectPath(sx + ox, sy + oy, sw, sh, tl + srad, tr + srad, br + srad, bl + srad);
            ctx.fillStyle = rgbaStr(r, g, b, a);
            ctx.fill();
          } else {
            // Cast pure blurred drop shadow via offscreen caster offset
            const OFF = 16384;
            ctx.save();
            ctx.shadowColor = rgbaStr(r, g, b, a);
            ctx.shadowBlur = blur * dpr;
            ctx.shadowOffsetX = (ox + OFF) * dpr;
            ctx.shadowOffsetY = oy * dpr;
            ctx.fillStyle = "#000";
            roundedRectPath(sx - OFF, sy, sw, sh, tl + srad, tr + srad, br + srad, bl + srad);
            ctx.fill();
            ctx.restore();
            curFont = "";
          }
          break;
        }
        case 4: { // RECT
          const x = stream[i++], y = stream[i++], w = stream[i++], h = stream[i++];
          const tl = stream[i++], tr = stream[i++], br = stream[i++], bl = stream[i++];
          const r = stream[i++], g = stream[i++], b = stream[i++], a = stream[i++];
          const gr = readGradient(stream, i, x, y, w, h);
          i = gr.idx;
          roundedRectPath(x, y, w, h, tl, tr, br, bl);
          ctx.fillStyle = gr.grad || rgbaStr(r, g, b, a);
          ctx.fill();
          break;
        }
        case 5: { // BORDER
          const x = stream[i++], y = stream[i++], w = stream[i++], h = stream[i++];
          const tl = stream[i++], tr = stream[i++], br = stream[i++], bl = stream[i++];
          const bt = stream[i++], brw = stream[i++], bb = stream[i++], blw = stream[i++];
          const r = stream[i++], g = stream[i++], b = stream[i++], a = stream[i++];
          i = applyDashStream(stream, i);
          const col = rgbaStr(r, g, b, a);
          const uniform = Math.abs(bt - brw) < 0.01 && Math.abs(bt - bb) < 0.01 &&
                          Math.abs(bt - blw) < 0.01 && bt > 0;
          if (uniform) {
            const hw = bt * 0.5;
            roundedRectPath(
              x + hw, y + hw, Math.max(0, w - bt), Math.max(0, h - bt),
              Math.max(0, tl - hw), Math.max(0, tr - hw),
              Math.max(0, br - hw), Math.max(0, bl - hw)
            );
            ctx.strokeStyle = col;
            ctx.lineWidth = bt;
            ctx.stroke();
            ctx.setLineDash([]);
          } else {
            ctx.setLineDash([]);
            ctx.fillStyle = col;
            if (bt > 0) ctx.fillRect(x, y, w, bt);
            if (bb > 0) ctx.fillRect(x, y + h - bb, w, bb);
            if (blw > 0) ctx.fillRect(x, y, blw, h);
            if (brw > 0) ctx.fillRect(x + w - brw, y, brw, h);
          }
          break;
        }
        case 6: { // TEXT
          const x = stream[i++], y = stream[i++];
          const sptr = stream[i++] | 0, slen = stream[i++] | 0;
          const fam = stream[i++] | 0, size = stream[i++];
          const weight = stream[i++] | 0, italic = stream[i++] > 0.5;
          const ls = stream[i++];
          const r = stream[i++], g = stream[i++], b = stream[i++], a = stream[i++];
          if (slen > 0) {
            setFont(fontSpec(fam, size, weight, italic));
            ctx.fillStyle = rgbaStr(r, g, b, a);
            const txt = decoder.decode(memU8.subarray(sptr, sptr + slen));
            const by = y + size * 0.53;
            if (Math.abs(ls) < 0.02) {
              ctx.fillText(txt, x, by);
            } else {
              let px = x;
              for (const ch of txt) {
                ctx.fillText(ch, px, by);
                px += ctx.measureText(ch).width + ls;
              }
            }
          }
          break;
        }
        case 7: { // LINE
          const x0 = stream[i++], y0 = stream[i++], x1 = stream[i++], y1 = stream[i++];
          const lw = stream[i++], cap = stream[i++] | 0;
          const r = stream[i++], g = stream[i++], b = stream[i++], a = stream[i++];
          i = applyDashStream(stream, i);
          ctx.beginPath();
          ctx.moveTo(x0, y0);
          ctx.lineTo(x1, y1);
          ctx.strokeStyle = rgbaStr(r, g, b, a);
          ctx.lineWidth = lw;
          ctx.lineCap = cap === 0 ? "round" : (cap === 2 ? "square" : "butt");
          ctx.stroke();
          ctx.setLineDash([]);
          break;
        }
        case 8: { // ARC
          const cx = stream[i++], cy = stream[i++], rad = stream[i++];
          const a0 = stream[i++], a1 = stream[i++], lw = stream[i++];
          const rcap = stream[i++] > 0.5;
          const r = stream[i++], g = stream[i++], b = stream[i++], a = stream[i++];
          i = applyDashStream(stream, i);
          ctx.beginPath();
          const col = rgbaStr(r, g, b, a);
          if (lw <= 0) {
            ctx.setLineDash([]);
            if (Math.abs(a1 - a0) < 6.28) ctx.moveTo(cx, cy);
            ctx.arc(cx, cy, rad, a0, a1);
            ctx.closePath();
            ctx.fillStyle = col;
            ctx.fill();
          } else {
            ctx.arc(cx, cy, rad, a0, a1);
            ctx.strokeStyle = col;
            ctx.lineWidth = lw;
            ctx.lineCap = rcap ? "round" : "butt";
            ctx.stroke();
            ctx.setLineDash([]);
          }
          break;
        }
        case 9: { // PATH
          const filled = stream[i++] > 0.5;
          const sw = stream[i++], cap = stream[i++] | 0;
          const r = stream[i++], g = stream[i++], b = stream[i++], a = stream[i++];
          i = applyDashStream(stream, i);
          const gradStart = i;
          const gtype = stream[i++];
          let nstops = 0;
          if (gtype !== 0) {
            i++; // angle
            nstops = stream[i++] | 0;
            i += nstops * 5;
          }
          const gx = stream[i++], gy = stream[i++], gw = stream[i++], gh = stream[i++];
          const gradObj = gtype !== 0 ? readGradient(stream, gradStart, gx, gy, gw, gh).grad : null;

          const count = stream[i++] | 0;
          ctx.beginPath();
          for (let k = 0; k < count; k++) {
            const pop = stream[i++] | 0;
            const x1 = stream[i++], y1 = stream[i++];
            const x2 = stream[i++], y2 = stream[i++];
            const px = stream[i++], py = stream[i++];
            if (pop === 0) ctx.moveTo(x1, y1);
            else if (pop === 1) ctx.lineTo(x1, y1);
            else if (pop === 2) ctx.bezierCurveTo(x1, y1, x2, y2, px, py);
            else if (pop === 3) ctx.closePath();
          }
          if (filled) {
            ctx.setLineDash([]);
            ctx.fillStyle = gradObj || rgbaStr(r, g, b, a);
            ctx.fill();
          } else {
            ctx.strokeStyle = rgbaStr(r, g, b, a);
            ctx.lineWidth = sw > 0 ? sw : 1.5;
            ctx.lineJoin = "round";
            ctx.lineCap = cap === 0 ? "round" : "butt";
            ctx.stroke();
            ctx.setLineDash([]);
          }
          break;
        }
        case 10: { // TRANSFORM_PUSH
          const ox = stream[i++], oy = stream[i++];
          const sc = stream[i++], rot = stream[i++];
          ctx.save();
          ctx.translate(ox, oy);
          if (Math.abs(rot) > 0.0001) ctx.rotate(rot);
          if (Math.abs(sc - 1) > 0.0001) ctx.scale(sc, sc);
          ctx.translate(-ox, -oy);
          clipDepth++;
          break;
        }
        case 11: { // CLIP_PATH
          const opCount = stream[i++] | 0;
          ctx.save();
          ctx.beginPath();
          for (let k = 0; k < opCount; k++) {
            const op = stream[i++] | 0;
            const x1 = stream[i++], y1 = stream[i++];
            const x2 = stream[i++], y2 = stream[i++];
            const x  = stream[i++], y  = stream[i++];
            if (op === 0) ctx.moveTo(x1, y1);
            else if (op === 1) ctx.lineTo(x1, y1);
            else if (op === 2) ctx.bezierCurveTo(x1, y1, x2, y2, x, y);
            else if (op === 3) ctx.closePath();
          }
          ctx.clip();
          clipDepth++;
          break;
        }
        case 12: { // INSET_SHADOW
          const x = stream[i++], y = stream[i++], w = stream[i++], h = stream[i++];
          const tl = stream[i++], tr = stream[i++], br = stream[i++], bl = stream[i++];
          const r = stream[i++], g = stream[i++], b = stream[i++], a = stream[i++];
          const ox = stream[i++], oy = stream[i++], blur = stream[i++], spread = stream[i++];
          if (w <= 0 || h <= 0 || a <= 0.001) break;
          ctx.save();
          roundedRectPath(x, y, w, h, tl, tr, br, bl);
          ctx.clip();
          ctx.shadowColor = rgbaStr(r, g, b, a);
          ctx.shadowBlur = blur * dpr;
          ctx.shadowOffsetX = ox * dpr;
          ctx.shadowOffsetY = oy * dpr;
          ctx.fillStyle = rgbaStr(r, g, b, 1);
          const pad = Math.max(blur * 2 + Math.abs(ox) + Math.abs(oy) + 32, 48);
          ctx.beginPath();
          ctx.rect(x - pad, y - pad, w + pad * 2, h + pad * 2);
          const hx = x + spread, hy = y + spread, hw = w - spread * 2, hh = h - spread * 2;
          if (hw > 1 && hh > 1) {
            ctx.roundRect(hx, hy, hw, hh, [Math.max(0, tl - spread), Math.max(0, tr - spread),
                                           Math.max(0, br - spread), Math.max(0, bl - spread)]);
          }
          ctx.fill("evenodd");
          ctx.restore();
          curFont = "";
          break;
        }
        case 13: { // BACKDROP_BLUR (frosted glass + saturation boost)
          const x = stream[i++], y = stream[i++], w = stream[i++], h = stream[i++];
          const tl = stream[i++], tr = stream[i++], br = stream[i++], bl = stream[i++];
          const r = stream[i++], g = stream[i++], b = stream[i++], a = stream[i++];
          const blur = stream[i++], sat = stream[i++], refraction = stream[i++];
          if (w <= 1 || h <= 1 || blur <= 0.2) break;
          if (!blurCanvas) { blurCanvas = document.createElement("canvas"); blurCtx = blurCanvas.getContext("2d"); }
          const pad = Math.ceil(blur * 2);
          const bw = Math.max(4, Math.ceil((w + pad * 2) * 0.5));
          const bh = Math.max(4, Math.ceil((h + pad * 2) * 0.5));
          if (blurCanvas.width < bw) blurCanvas.width = bw;
          if (blurCanvas.height < bh) blurCanvas.height = bh;
          blurCtx.save();
          blurCtx.clearRect(0, 0, bw, bh);
          blurCtx.filter = `blur(${(blur * 0.5).toFixed(1)}px) saturate(${Math.round((sat || 1.18) * 100)}%)`;
          blurCtx.drawImage(renderCanvas, (x - pad) * dpr, (y - pad) * dpr, (w + pad * 2) * dpr, (h + pad * 2) * dpr, 0, 0, bw, bh);
          blurCtx.restore();
          if (refraction > 0.05) {
            const scaleX = bw / (w + pad * 2), scaleY = bh / (h + pad * 2);
            refractBlurImage(blurCtx, bw, bh, pad * scaleX, pad * scaleY,
                            w * scaleX, h * scaleY, refraction * scaleX, refraction * scaleY);
          }
          ctx.save();
          roundedRectPath(x, y, w, h, tl, tr, br, bl);
          ctx.clip();
          ctx.drawImage(blurCanvas, 0, 0, bw, bh, x - pad, y - pad, w + pad * 2, h + pad * 2);
          if (a > 0.001) { ctx.fillStyle = rgbaStr(r, g, b, a); ctx.fill(); }
          ctx.restore();
          curFont = "";
          break;
        }
        case 14: { // BLEND_MODE
          const mode = stream[i++] | 0;
          ctx.globalCompositeOperation = BLEND_MAP[mode] || "source-over";
          break;
        }
        case 15: { // IMAGE (with UV atlas rect, rounded mask, tint, & 9-slice)
          const x = stream[i++], y = stream[i++], w = stream[i++], h = stream[i++];
          const tl = stream[i++], tr = stream[i++], br = stream[i++], bl = stream[i++];
          const r = stream[i++], g = stream[i++], b = stream[i++], a = stream[i++];
          const imgId = stream[i++] | 0, ptr = stream[i++] | 0;
          const tw = stream[i++] | 0, th = stream[i++] | 0;
          const gen = stream[i++] | 0, flags = stream[i++] | 0;
          const u0 = stream[i++], v0 = stream[i++], u1 = stream[i++], v1 = stream[i++];
          const is9 = stream[i++] > 0.5;
          let nl = 0, nt = 0, nr = 0, nb = 0;
          if (is9) { nl = stream[i++]; nt = stream[i++]; nr = stream[i++]; nb = stream[i++]; }
          if (tw <= 0 || th <= 0 || w <= 0 || h <= 0 || a <= 0.001 || !ptr) break;
          const src = getCachedImage(memU8, imgId, ptr, tw, th, gen);
          ctx.save();
          ctx.globalAlpha *= a;
          ctx.imageSmoothingEnabled = (flags & 1) === 0;
          if (is9) {
            const sx = [0, nl, tw - nr, tw], sy = [0, nt, th - nb, th];
            const dx = [x, x + nl, x + w - nr, x + w], dy = [y, y + nt, y + h - nb, y + h];
            for (let row = 0; row < 3; row++) {
              for (let col = 0; col < 3; col++) {
                const sw2 = sx[col+1] - sx[col], sh2 = sy[row+1] - sy[row];
                const dw2 = dx[col+1] - dx[col], dh2 = dy[row+1] - dy[row];
                if (sw2 > 0 && sh2 > 0 && dw2 > 0 && dh2 > 0)
                  ctx.drawImage(src, sx[col], sy[row], sw2, sh2, dx[col], dy[row], dw2, dh2);
              }
            }
          } else {
            roundedRectPath(x, y, w, h, tl, tr, br, bl);
            ctx.clip();
            ctx.drawImage(src, u0 * tw, v0 * th, (u1 - u0) * tw, (v1 - v0) * th, x, y, w, h);
          }
          void r; void g; void b;
          ctx.restore();
          break;
        }
        default:
          i = len; // Defensive abort on unknown opcode
          break;
      }
    }

    while (clipDepth > 0) {
      ctx.restore();
      clipDepth--;
    }
    ctx.restore();
  }

  // Smooth 60+ fps requestAnimationFrame loop
  let prevTime = performance.now();
  let lastCursor = -1;

  function tick(now) {
    const dt = Math.min(0.05, Math.max(0.001, (now - prevTime) * 0.001));
    prevTime = now;

    syncCanvasSize();
    const len = ex.vl_wasm_frame(logicalW, logicalH, dt);
    if (len > 0) {
      const sptr = ex.vl_wasm_stream_ptr();
      const stream = new Float32Array(wasmMem.buffer, sptr, len);
      executeStream(stream, len);
      if (presentFrame) presentFrame(renderCanvas, canvas.width, canvas.height);
    }

    const cur = ex.vl_wasm_cursor();
    if (cur !== lastCursor) {
      canvas.style.cursor = CURSOR_MAP[cur] || "default";
      lastCursor = cur;
    }

    requestAnimationFrame(tick);
  }

  // Prime frame 1 + frame 2 immediately so layout & interactive hit boxes are live at t=0
  const len0 = ex.vl_wasm_frame(logicalW, logicalH, 0.016);
  if (len0 > 0) {
    executeStream(new Float32Array(wasmMem.buffer, ex.vl_wasm_stream_ptr(), len0), len0);
    if (presentFrame) presentFrame(renderCanvas, canvas.width, canvas.height);
  }
  requestAnimationFrame(tick);

  return { exports: ex, backend: presentFrame ? "webgpu-present" : "canvas2d" };
}
