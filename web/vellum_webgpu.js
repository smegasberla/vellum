/*
 * vellum_webgpu.js — WebGPU presentation adapter for the Vellum WASM browser host.
 *
 * The current command-stream rasterizer is Canvas2D; this module presents its HiDPI surface
 * through a WebGPU texture/blit pass and falls back to direct Canvas2D when WebGPU is absent.
 * WGSL analytic UI/blur pipelines below are retained as the GPU command-renderer foundation.
 */

import { mountVellum } from "./vellum_canvas.js";

const VL_WGSL_UBER = /* wgsl */ `
struct Globals {
  view : vec2f,
  fb   : vec2f,
};
@group(0) @binding(0) var<uniform> u_glob : Globals;
@group(0) @binding(1) var u_samp : sampler;
@group(0) @binding(2) var u_tex  : texture_2d<f32>;

struct VSIn {
  @location(0) pos   : vec2f,
  @location(1) local : vec2f,
  @location(2) half  : vec2f,
  @location(3) uv    : vec2f,
  @location(4) col   : vec4f,
  @location(5) rad   : vec4f,
  @location(6) aux0  : vec4f,
  @location(7) aux1  : vec4f,
};

struct VSOut {
  @builtin(position) clip  : vec4f,
  @location(0) local : vec2f,
  @location(1) half  : vec2f,
  @location(2) uv    : vec2f,
  @location(3) col   : vec4f,
  @location(4) rad   : vec4f,
  @location(5) aux0  : vec4f,
  @location(6) aux1  : vec4f,
};

@vertex fn vs_main(v : VSIn) -> VSOut {
  var o : VSOut;
  let ndc = vec2f((v.pos.x / u_glob.view.x) * 2.0 - 1.0, 1.0 - (v.pos.y / u_glob.view.y) * 2.0);
  o.clip  = vec4f(ndc, 0.0, 1.0);
  o.local = v.local; o.half = v.half; o.uv = v.uv;
  o.col   = v.col;   o.rad  = v.rad;  o.aux0 = v.aux0; o.aux1 = v.aux1;
  return o;
}

fn sdRoundBox(p : vec2f, b : vec2f, r : vec4f) -> f32 {
  let rr  = select(r.xw, r.yz, p.x > 0.0);
  let rad = clamp(select(rr.x, rr.y, p.y > 0.0), 0.0, max(0.0, min(b.x, b.y)));
  let q   = abs(p) - b + vec2f(rad);
  return min(max(q.x, q.y), 0.0) + length(max(q, vec2f(0.0))) - rad;
}

fn erfApprox(x : f32) -> f32 {
  let s = sign(x); let a = abs(x);
  let t = 1.0 / (1.0 + 0.3275911 * a);
  let y = 1.0 - (((((1.061405429*t - 1.453152027)*t + 1.421413741)*t
                    - 0.284496736)*t + 0.254829592)*t) * exp(-a * a);
  return s * y;
}

fn gaussBox(p : vec2f, b : vec2f, r : vec4f, blur : f32) -> f32 {
  let sig = max(0.35, blur * 0.52);
  return clamp(0.5 - 0.5 * erfApprox(sdRoundBox(p, b, r) / (sig * 1.41421356)), 0.0, 1.0);
}

@fragment fn fs_main(v : VSOut) -> @location(0) vec4f {
  let mode = i32(v.aux0.x + 0.5);
  let d    = sdRoundBox(v.local, v.half, v.rad);
  let aa   = max(0.55, fwidth(d));
  let tx   = textureSample(u_tex, u_samp, v.uv);

  if (mode == 0) { // Rounded Rect
    let a = v.col.a * clamp(0.5 - d / aa, 0.0, 1.0);
    return vec4f(v.col.rgb * a, a);
  }
  if (mode == 1) { // Rounded Border (+ dash)
    let bw  = max(0.5, v.aux0.y);
    var cov = max(0.0, clamp(0.5 - d / aa, 0.0, 1.0) - clamp(0.5 - (d + bw) / aa, 0.0, 1.0));
    if (v.aux1.x > 0.05) {
      let per = v.aux1.x + max(0.1, v.aux1.y);
      let s   = abs(v.local.x) + abs(v.local.y) + v.aux1.z;
      let m   = s - floor(s / per) * per;
      cov    *= select(0.0, 1.0, m < v.aux1.x);
    }
    let a = v.col.a * cov;
    return vec4f(v.col.rgb * a, a);
  }
  if (mode == 2) { // Gaussian Drop Shadow
    let bh  = max(vec2f(0.5), v.half + vec2f(v.aux0.z));
    let rr  = max(vec4f(0.0), v.rad + vec4f(v.aux0.z));
    let cov = select(clamp(0.5 - sdRoundBox(v.local, bh, rr) / aa, 0.0, 1.0),
                     gaussBox(v.local, bh, rr, v.aux0.y), v.aux0.y > 0.5);
    let a = v.col.a * cov;
    return vec4f(v.col.rgb * a, a);
  }
  if (mode == 3) { // Gaussian Inset Shadow
    let outer = clamp(0.5 - d / aa, 0.0, 1.0);
    let hh    = max(vec2f(0.0), v.half - vec2f(v.aux0.z));
    let hr    = max(vec4f(0.0), v.rad - vec4f(v.aux0.z));
    let hole  = gaussBox(v.local - v.aux1.xy, hh, hr, max(0.6, v.aux0.y));
    let a     = v.col.a * outer * (1.0 - hole);
    return vec4f(v.col.rgb * a, a);
  }
  if (mode == 4) { // Rounded Texture / Atlas / 9-Slice
    let cov = select(clamp(0.5 - d / aa, 0.0, 1.0), 1.0, v.aux0.y > 0.5);
    let a   = tx.a * v.col.a * cov;
    return vec4f(tx.rgb * v.col.rgb * a, a);
  }
  if (mode == 7) { // Dual-Kawase Frosted Glass Backdrop
    let cov  = clamp(0.5 - d / aa, 0.0, 1.0);
    let luma = dot(tx.rgb, vec3f(0.2126, 0.7152, 0.0722));
    let sat  = clamp(vec3f(luma) + (tx.rgb - vec3f(luma)) * v.aux0.y, vec3f(0.0), vec3f(1.0));
    let gls  = sat * (1.0 - v.col.a) + v.col.rgb * v.col.a;
    return vec4f(gls * cov, cov);
  }
  return vec4f(v.col.rgb * v.col.a, v.col.a);
}
`;

const VL_WGSL_KAWASE = /* wgsl */ `
struct BlurU { hp : vec2f, offset : f32, is_up : f32 };
@group(0) @binding(0) var<uniform> u_b : BlurU;
@group(0) @binding(1) var u_s : sampler;
@group(0) @binding(2) var u_t : texture_2d<f32>;

struct Out { @builtin(position) p : vec4f, @location(0) uv : vec2f };
@vertex fn vs(@builtin(vertex_index) i : u32) -> Out {
  let pos = vec2f(select(-1.0, 3.0, i == 1u), select(-1.0, 3.0, i == 2u));
  return Out(vec4f(pos, 0.0, 1.0), vec2f(pos.x * 0.5 + 0.5, 0.5 - pos.y * 0.5));
}
@fragment fn fs(v : Out) -> @location(0) vec4f {
  let d = u_b.hp * u_b.offset;
  if (u_b.is_up < 0.5) {
    var s = textureSample(u_t, u_s, v.uv) * 4.0;
    s += textureSample(u_t, u_s, v.uv - d) + textureSample(u_t, u_s, v.uv + d);
    s += textureSample(u_t, u_s, v.uv + vec2f(d.x, -d.y)) + textureSample(u_t, u_s, v.uv - vec2f(d.x, -d.y));
    return s * (1.0 / 8.0);
  }
  var s = textureSample(u_t, u_s, v.uv + vec2f(-2.0*d.x, 0.0)) + textureSample(u_t, u_s, v.uv + vec2f(2.0*d.x, 0.0));
  s += textureSample(u_t, u_s, v.uv + vec2f(0.0, 2.0*d.y)) + textureSample(u_t, u_s, v.uv + vec2f(0.0, -2.0*d.y));
  s += (textureSample(u_t, u_s, v.uv + vec2f(-d.x, d.y)) + textureSample(u_t, u_s, v.uv + vec2f(d.x, d.y)) +
        textureSample(u_t, u_s, v.uv + vec2f(d.x, -d.y)) + textureSample(u_t, u_s, v.uv + vec2f(-d.x, -d.y))) * 2.0;
  return s * (1.0 / 12.0);
}
`;

const VL_WGSL_PRESENT = /* wgsl */ `
@group(0) @binding(0) var u_sampler : sampler;
@group(0) @binding(1) var u_surface : texture_2d<f32>;
struct PresentOut { @builtin(position) p : vec4f, @location(0) uv : vec2f };
@vertex fn present_vs(@builtin(vertex_index) i : u32) -> PresentOut {
  let p = vec2f(select(-1.0, 3.0, i == 1u), select(-1.0, 3.0, i == 2u));
  var o : PresentOut;
  o.p = vec4f(p, 0.0, 1.0);
  o.uv = vec2f(p.x * 0.5 + 0.5, 0.5 - p.y * 0.5);
  return o;
}
@fragment fn present_fs(v : PresentOut) -> @location(0) vec4f {
  return textureSample(u_surface, u_sampler, v.uv);
}
`;

export async function createVellumWebGPUPipelines(device, format) {
  const uberMod = device.createShaderModule({ code: VL_WGSL_UBER });
  const blurMod = device.createShaderModule({ code: VL_WGSL_KAWASE });
  const stride  = 28 * 4;
  const attrs = [
    { shaderLocation: 0, offset: 0,  format: "float32x2" },
    { shaderLocation: 1, offset: 8,  format: "float32x2" },
    { shaderLocation: 2, offset: 16, format: "float32x2" },
    { shaderLocation: 3, offset: 24, format: "float32x2" },
    { shaderLocation: 4, offset: 32, format: "float32x4" },
    { shaderLocation: 5, offset: 48, format: "float32x4" },
    { shaderLocation: 6, offset: 64, format: "float32x4" },
    { shaderLocation: 7, offset: 80, format: "float32x4" },
  ];
  const makeBlend = (srcRGB, dstRGB, op = "add") => ({
    color: { srcFactor: srcRGB, dstFactor: dstRGB, operation: op },
    alpha: { srcFactor: "one",  dstFactor: "one-minus-src-alpha", operation: "add" },
  });
  const blends = {
    normal:   makeBlend("one", "one-minus-src-alpha"),
    add:      makeBlend("one", "one"),
    screen:   makeBlend("one", "one-minus-src"),
    multiply: makeBlend("dst", "one-minus-src-alpha"),
  };
  const pipelines = {};
  for (const [name, blend] of Object.entries(blends)) {
    pipelines[name] = device.createRenderPipeline({
      layout: "auto",
      vertex: { module: uberMod, entryPoint: "vs_main", buffers: [{ arrayStride: stride, attributes: attrs }] },
      fragment: { module: uberMod, entryPoint: "fs_main", targets: [{ format, blend }] },
      primitive: { topology: "triangle-list" },
    });
  }
  const kawase = device.createRenderPipeline({
    layout: "auto",
    vertex: { module: blurMod, entryPoint: "vs" },
    fragment: { module: blurMod, entryPoint: "fs", targets: [{ format }] },
    primitive: { topology: "triangle-list" },
  });
  const sampler = device.createSampler({ magFilter: "linear", minFilter: "linear", mipmapFilter: "linear" });
  return { pipelines, kawase, sampler };
}

export async function mountVellumWebGPU(canvas, wasmUrl, { theme = 0, onGPUReady } = {}) {
  if (typeof navigator === "undefined" || !navigator.gpu) {
    return mountVellum(canvas, wasmUrl, { theme });
  }

  let adapter = null, device = null, context = null, fallbackCanvas = canvas;
  let format = "";
  let presentPipeline = null, presentSampler = null;
  try {
    adapter = await navigator.gpu.requestAdapter({ powerPreference: "high-performance" });
    if (!adapter) throw new Error("No WebGPU adapter found");
    device = await adapter.requestDevice();
    format = navigator.gpu.getPreferredCanvasFormat();

    const module = device.createShaderModule({ code: VL_WGSL_PRESENT });
    if (module.getCompilationInfo) {
      const info = await module.getCompilationInfo();
      const errors = info.messages.filter((m) => m.type === "error");
      if (errors.length) throw new Error(errors.map((m) => m.message).join("\\n"));
    }
    presentPipeline = device.createRenderPipeline({
      layout: "auto",
      vertex: { module, entryPoint: "present_vs" },
      fragment: { module, entryPoint: "present_fs", targets: [{ format }] },
      primitive: { topology: "triangle-list" },
    });
    presentSampler = device.createSampler({ magFilter: "linear", minFilter: "linear" });
    context = canvas.getContext("webgpu");
    if (!context) throw new Error("Canvas WebGPU context unavailable");
    context.configure({ device, format, alphaMode: "opaque" });
  } catch (err) {
    console.warn("Vellum WebGPU unavailable; using Canvas2D.", err);
    if (context && canvas.parentNode) {
      /* A canvas context type is permanent; replace it before requesting a 2D fallback. */
      fallbackCanvas = canvas.cloneNode(false);
      canvas.parentNode.replaceChild(fallbackCanvas, canvas);
    }
    if (device) device.destroy();
    return mountVellum(fallbackCanvas, wasmUrl, { theme });
  }

  let surfaceTexture = null, surfaceBindGroup = null;
  let surfaceW = 0, surfaceH = 0;
  function presentFrame(source, width, height) {
    if (width <= 0 || height <= 0) return;
    if (!surfaceTexture || surfaceW !== width || surfaceH !== height) {
      if (surfaceTexture) surfaceTexture.destroy();
      surfaceW = width;
      surfaceH = height;
      surfaceTexture = device.createTexture({
        size: { width, height, depthOrArrayLayers: 1 },
        format: "rgba8unorm",
        usage: GPUTextureUsage.COPY_DST | GPUTextureUsage.TEXTURE_BINDING,
      });
      surfaceBindGroup = device.createBindGroup({
        layout: presentPipeline.getBindGroupLayout(0),
        entries: [
          { binding: 0, resource: presentSampler },
          { binding: 1, resource: surfaceTexture.createView() },
        ],
      });
    }

    device.queue.copyExternalImageToTexture(
      { source }, { texture: surfaceTexture }, { width, height }
    );
    const encoder = device.createCommandEncoder();
    const pass = encoder.beginRenderPass({
      colorAttachments: [{
        view: context.getCurrentTexture().createView(),
        clearValue: { r: 0, g: 0, b: 0, a: 1 },
        loadOp: "clear",
        storeOp: "store",
      }],
    });
    pass.setPipeline(presentPipeline);
    pass.setBindGroup(0, surfaceBindGroup);
    pass.draw(3);
    pass.end();
    device.queue.submit([encoder.finish()]);
  }

  const runtime = await mountVellum(canvas, wasmUrl, { theme, presentFrame });
  if (onGPUReady) onGPUReady({ adapter, device, context, format, runtime });
  return runtime;
}
