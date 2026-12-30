export interface CoverAccentResult {
  accent: string;
  accentFg: string;
}

const accentCache = new Map<string, CoverAccentResult | null>();

function clamp(v: number, lo: number, hi: number): number {
  return Math.max(lo, Math.min(hi, v));
}

function parseRgb(rgb: string): [number, number, number] {
  const m = rgb.match(/\d+/g);
  if (!m || m.length < 3) return [29, 215, 96];
  return [Number(m[0]), Number(m[1]), Number(m[2])];
}

function hueToRgb(p: number, q: number, t: number): number {
  let x = t;
  if (x < 0) x += 1;
  if (x > 1) x -= 1;
  if (x < 1 / 6) return p + (q - p) * 6 * x;
  if (x < 1 / 2) return q;
  if (x < 2 / 3) return p + (q - p) * (2 / 3 - x) * 6;
  return p;
}

function accentFgFor(r: number, g: number, b: number): string {
  const luma = (r * 299 + g * 587 + b * 114) / 1000;
  return luma > 142 ? 'rgb(0, 0, 0)' : 'rgb(255, 255, 255)';
}

function normalizeAccent(
  rRaw: number,
  gRaw: number,
  bRaw: number,
  fallbackRgb: [number, number, number],
): CoverAccentResult {
  const r = rRaw / 255;
  const g = gRaw / 255;
  const b = bRaw / 255;

  const mx = Math.max(r, g, b);
  const mn = Math.min(r, g, b);
  const d = mx - mn;
  const l = (mx + mn) * 0.5;

  let h = 0;
  let s = 0;
  if (d > 1e-4) {
    s = l > 0.5 ? d / (2 - mx - mn) : d / (mx + mn);
    if (mx === r) h = (g - b) / d + (g < b ? 6 : 0);
    else if (mx === g) h = (b - r) / d + 2;
    else h = (r - g) / d + 4;
    h /= 6;
  }

  let nr: number;
  let ng: number;
  let nb: number;

  if (s < 0.14) {
    // Monochrome / neutral cover: keep refined tone gently tinted toward fallback emerald
    const base = clamp(l, 0.58, 0.78);
    nr = Math.round(clamp(base * 255 * 0.78 + fallbackRgb[0] * 0.22, 0, 255));
    ng = Math.round(clamp(base * 255 * 0.78 + fallbackRgb[1] * 0.22, 0, 255));
    nb = Math.round(clamp(base * 255 * 0.78 + fallbackRgb[2] * 0.22, 0, 255));
  } else {
    const ns = clamp(s, 0.62, 0.92);
    const nl = clamp(l, 0.54, 0.66);
    const q = nl < 0.5 ? nl * (1 + ns) : nl + ns - nl * ns;
    const p = 2 * nl - q;
    nr = Math.round(clamp(hueToRgb(p, q, h + 1 / 3) * 255, 0, 255));
    ng = Math.round(clamp(hueToRgb(p, q, h) * 255, 0, 255));
    nb = Math.round(clamp(hueToRgb(p, q, h - 1 / 3) * 255, 0, 255));
  }

  return {
    accent: `rgb(${nr}, ${ng}, ${nb})`,
    accentFg: accentFgFor(nr, ng, nb),
  };
}

function sampleDominantRgb(data: Uint8ClampedArray): [number, number, number] | null {
  let sumR = 0;
  let sumG = 0;
  let sumB = 0;
  let sumW = 0;
  let fallR = 0;
  let fallG = 0;
  let fallB = 0;
  let fallW = 0;

  for (let i = 0; i < data.length; i += 4) {
    const a = data[i + 3];
    if (a < 160) continue;
    const r = data[i];
    const g = data[i + 1];
    const b = data[i + 2];
    const mx = Math.max(r, g, b);
    const mn = Math.min(r, g, b);
    const sat = mx - mn;
    const luma = (r * 299 + g * 587 + b * 114) / 1000;

    fallR += r;
    fallG += g;
    fallB += b;
    fallW += 1;

    // Deprioritize near-black/near-white neutral borders
    if (luma < 22 || luma > 238) continue;
    const satNorm = sat / 255;
    const w = 0.08 + satNorm * satNorm * 4.5 + (mx > 64 && mn < 210 ? 0.25 : 0);
    sumR += r * w;
    sumG += g * w;
    sumB += b * w;
    sumW += w;
  }

  if (sumW > 0.5) {
    return [sumR / sumW, sumG / sumW, sumB / sumW];
  }
  if (fallW > 0) {
    return [fallR / fallW, fallG / fallW, fallB / fallW];
  }
  return null;
}

export async function extractCoverAccent(
  url: string,
  fallbackAccent: string,
): Promise<CoverAccentResult | null> {
  const key = url.trim();
  if (!key) return null;
  if (accentCache.has(key)) return accentCache.get(key) ?? null;

  const fallbackRgb = parseRgb(fallbackAccent);

  return new Promise<CoverAccentResult | null>((resolve) => {
    const img = new Image();
    img.crossOrigin = 'anonymous';
    img.decoding = 'async';

    const finish = (result: CoverAccentResult | null) => {
      if (accentCache.size > 160) accentCache.clear();
      accentCache.set(key, result);
      resolve(result);
    };

    img.onload = () => {
      try {
        const size = 64;
        const canvas = document.createElement('canvas');
        canvas.width = size;
        canvas.height = size;
        const ctx = canvas.getContext('2d', { willReadFrequently: true });
        if (!ctx) return finish(null);
        ctx.drawImage(img, 0, 0, size, size);
        const { data } = ctx.getImageData(0, 0, size, size);
        const rgb = sampleDominantRgb(data);
        if (!rgb) return finish(null);
        finish(normalizeAccent(rgb[0], rgb[1], rgb[2], fallbackRgb));
      } catch {
        // Canvas tainted by CORS or unavailable
        finish(null);
      }
    };

    img.onerror = () => finish(null);
    img.src = key;
  });
}
