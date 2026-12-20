import React, { useEffect, useMemo, useRef, useState } from 'react';
import type { KpTheme } from '../themes';
import type { LyricLine, MediaTrack, RadioStation, WeatherData, WeatherLocation } from '../types';
import { describeWeatherCode, formatWeatherLocationShort } from '../utils/weather';
import { R36SButtonIcon, rgbToRgba } from './R36SIcons';

export const SCREENSAVER_TIMEOUT_OPTIONS = [0, 30, 60, 120, 300] as const;

export function formatScreensaverTimeout(sec: number): string {
  if (sec <= 0) return 'Desativado';
  if (sec < 60) return `${sec} segundos`;
  if (sec === 60) return '60 segundos';
  return `${Math.round(sec / 60)} minutos`;
}

export const SCREENSAVER_VIZ_LABELS = [
  'Auto (Alternar)',
  'MilkDrop Plasma',
  'Alquimia Fractal',
  'Túnel Hiperespaço',
  'Nebulosa Líquida',
  'Espirógrafo Áureo',
  'Vórtice Caleidoscópio',
  'Supernova 3D',
  'Ondas de Seda',
  'Rede Sináptica',
  'Corona Solar',
] as const;

// Cache Web Audio analyser per HTMLAudioElement so reopening never fails
const audioAnalyserCache = new WeakMap<
  HTMLAudioElement,
  { ctx: AudioContext; analyser: AnalyserNode; data: Uint8Array<ArrayBuffer> }
>();

function getOrAttachAnalyser(audio: HTMLAudioElement | null) {
  if (!audio) return null;
  const cached = audioAnalyserCache.get(audio);
  if (cached) {
    if (cached.ctx.state === 'suspended') {
      cached.ctx.resume().catch(() => {});
    }
    return cached;
  }
  try {
    const AudioCtx = window.AudioContext || (window as unknown as { webkitAudioContext?: typeof AudioContext }).webkitAudioContext;
    if (!AudioCtx) return null;
    const ctx = new AudioCtx();
    const src = ctx.createMediaElementSource(audio);
    const analyser = ctx.createAnalyser();
    analyser.fftSize = 128;
    analyser.smoothingTimeConstant = 0.78;
    src.connect(analyser);
    analyser.connect(ctx.destination);
    const data = new Uint8Array(new ArrayBuffer(analyser.frequencyBinCount));
    const bundle = { ctx, analyser, data };
    audioAnalyserCache.set(audio, bundle);
    return bundle;
  } catch {
    return null;
  }
}

export interface ScreensaverOverlayProps {
  theme: KpTheme;
  audioElement: HTMLAudioElement | null;
  isPlaying: boolean;
  activeTrack: MediaTrack | null;
  activeRadio: RadioStation | null;
  lyrics?: LyricLine[];
  activeLyricIndex: number;
  weatherData: WeatherData | null;
  weatherLocation: WeatherLocation | null;
  vizStyle: number;
  showClockWeather: boolean;
  showLyrics: boolean;
  onCycleViz: (dir: 1 | -1) => void;
  onToggleClockWeather: () => void;
  onToggleLyrics: () => void;
  onExit: () => void;
}

function formatPtDate(now: Date): string {
  const days = ['Domingo', 'Segunda', 'Terça', 'Quarta', 'Quinta', 'Sexta', 'Sábado'];
  const months = ['jan', 'fev', 'mar', 'abr', 'mai', 'jun', 'jul', 'ago', 'set', 'out', 'nov', 'dez'];
  const dd = String(now.getDate()).padStart(2, '0');
  return `${days[now.getDay()]}, ${dd} de ${months[now.getMonth()]}`;
}

export const ScreensaverOverlay: React.FC<ScreensaverOverlayProps> = ({
  theme,
  audioElement,
  isPlaying,
  activeTrack,
  activeRadio,
  lyrics,
  activeLyricIndex,
  weatherData,
  weatherLocation,
  vizStyle,
  showClockWeather,
  showLyrics,
  onCycleViz,
  onToggleClockWeather,
  onToggleLyrics,
  onExit,
}) => {
  const canvasRef = useRef<HTMLCanvasElement | null>(null);
  const [now, setNow] = useState<Date>(() => new Date());
  const [hintVisible, setHintVisible] = useState<boolean>(true);
  const [autoCycleIdx, setAutoCycleIdx] = useState<number>(1);
  const hintTimerRef = useRef<number | null>(null);

  const flashHint = () => {
    setHintVisible(true);
    if (hintTimerRef.current) window.clearTimeout(hintTimerRef.current);
    hintTimerRef.current = window.setTimeout(() => setHintVisible(false), 4500);
  };

  useEffect(() => {
    flashHint();
    return () => {
      if (hintTimerRef.current) window.clearTimeout(hintTimerRef.current);
    };
  }, [vizStyle, showClockWeather, showLyrics]);

  useEffect(() => {
    const id = window.setInterval(() => setNow(new Date()), 1000);
    return () => window.clearInterval(id);
  }, []);

  useEffect(() => {
    if (vizStyle !== 0) return;
    const id = window.setInterval(() => {
      setAutoCycleIdx((i) => (i % 10) + 1);
    }, 18000);
    return () => window.clearInterval(id);
  }, [vizStyle]);

  const effectiveViz = vizStyle === 0 ? autoCycleIdx : vizStyle;

  // 60fps Winamp MilkDrop / Windows Media Player Alchemy-inspired renderer with feedback warp trails
  useEffect(() => {
    const canvas = canvasRef.current;
    if (!canvas) return;
    const ctx = canvas.getContext('2d', { alpha: false });
    if (!ctx) return;

    const fbCanvas = document.createElement('canvas');
    const fbCtx = fbCanvas.getContext('2d');

    const analyserBundle = getOrAttachAnalyser(audioElement);
    const waveBytes = analyserBundle
      ? new Uint8Array(new ArrayBuffer(analyserBundle.analyser.fftSize))
      : null;
    const bands = new Float32Array(32);
    const peaks = new Float32Array(32);
    const wave = new Float32Array(96);
    let raf = 0;
    const startTs = performance.now();
    let lastBeatPulse = 0;
    let prevBass = 0;

    // Persistent particles for Nebulosa / Rede Sináptica / Túnel
    const nodes = Array.from({ length: 34 }, (_, i) => ({
      x: Math.sin(i * 12.9898) * 0.5 + 0.5,
      y: Math.cos(i * 78.233) * 0.5 + 0.5,
      vx: Math.sin(i * 4.7) * 0.032,
      vy: Math.cos(i * 6.3) * 0.032,
      phase: i * 0.71,
    }));

    const seedTitle = activeRadio?.name || activeTrack?.title || 'kplayer';
    let seed = 37;
    for (let i = 0; i < seedTitle.length; i++) {
      seed = (seed * 31 + seedTitle.charCodeAt(i)) >>> 0;
    }
    const bpmHz = 1.75 + (seed % 55) * 0.014;

    const feedbackWarp = (
      w: number,
      h: number,
      scale: number,
      rot: number,
      fadeAlpha: number,
      shiftX = 0,
      shiftY = 0
    ) => {
      if (!fbCtx) {
        ctx.fillStyle = `rgba(3, 4, 12, ${fadeAlpha})`;
        ctx.fillRect(0, 0, w, h);
        return;
      }
      ctx.save();
      ctx.globalCompositeOperation = 'source-over';
      ctx.fillStyle = '#03040a';
      ctx.fillRect(0, 0, w, h);
      ctx.translate(w / 2 + shiftX, h / 2 + shiftY);
      ctx.rotate(rot);
      ctx.scale(scale, scale);
      ctx.globalAlpha = 1 - fadeAlpha;
      ctx.drawImage(fbCanvas, -w / 2, -h / 2, w, h);
      ctx.restore();
    };

    const snapshotFeedback = (w: number, h: number) => {
      if (!fbCtx) return;
      fbCtx.save();
      fbCtx.globalCompositeOperation = 'source-over';
      fbCtx.clearRect(0, 0, w, h);
      fbCtx.drawImage(canvas, 0, 0, canvas.width, canvas.height, 0, 0, w, h);
      fbCtx.restore();
    };

    const draw = (ts: number) => {
      const rect = canvas.getBoundingClientRect();
      const dpr = Math.min(window.devicePixelRatio || 1, 1.5);
      const w = Math.max(320, Math.round(rect.width));
      const h = Math.max(240, Math.round(rect.height));
      const cw = Math.round(w * dpr);
      const ch = Math.round(h * dpr);
      if (canvas.width !== cw || canvas.height !== ch) {
        canvas.width = cw;
        canvas.height = ch;
        fbCanvas.width = w;
        fbCanvas.height = h;
        if (fbCtx) {
          fbCtx.fillStyle = '#03040a';
          fbCtx.fillRect(0, 0, w, h);
        }
      }
      ctx.setTransform(dpr, 0, 0, dpr, 0, 0);

      const t = (ts - startTs) / 1000;

      // Read real Web Audio FFT + waveform if signal is present; otherwise synthesize rich spectrum
      let realSignal = false;
      if (analyserBundle && isPlaying) {
        analyserBundle.analyser.getByteFrequencyData(analyserBundle.data);
        let sum = 0;
        for (let i = 0; i < 32; i++) sum += analyserBundle.data[i];
        if (sum > 24) {
          realSignal = true;
          for (let i = 0; i < 32; i++) {
            const v = Math.min(1, analyserBundle.data[i] / 225);
            bands[i] = bands[i] * 0.52 + v * 0.48;
            peaks[i] = bands[i] > peaks[i] ? bands[i] : Math.max(bands[i], peaks[i] - 0.015);
          }
          if (waveBytes) {
            analyserBundle.analyser.getByteTimeDomainData(waveBytes);
            for (let i = 0; i < wave.length; i++) {
              const idx = Math.floor((i / wave.length) * waveBytes.length);
              wave[i] = wave[i] * 0.4 + ((waveBytes[idx] - 128) / 128) * 0.6;
            }
          }
        }
      }

      if (!realSignal) {
        const energyScale = isPlaying ? 1.0 : 0.22;
        const beatPhase = (t * bpmHz) % 1;
        const kick = Math.pow(Math.max(0, 1 - beatPhase * 2.9), 2.1);
        const snare = Math.pow(Math.max(0, 1 - Math.abs(beatPhase - 0.5) * 5.2), 2.0);
        for (let i = 0; i < 32; i++) {
          const norm = i / 31;
          const w1 = 0.5 + 0.5 * Math.sin(t * (2.5 + norm * 4.2) + i * 0.55);
          const w2 = 0.5 + 0.5 * Math.cos(t * (3.9 - norm * 1.8) + i * 1.15 + (seed % 17));
          const w3 = 0.5 + 0.5 * Math.sin(t * 7.1 + i * 0.37);
          let target = 0.16 + 0.38 * w1 * w2 + 0.18 * w3;
          if (i < 8) target += kick * (0.62 - norm * 0.75);
          else if (i < 20) target += snare * 0.36 + kick * 0.18;
          else target += 0.30 * w3 * w1;
          target = Math.max(0.04, Math.min(1, target * energyScale));
          bands[i] = bands[i] * 0.60 + target * 0.40;
          peaks[i] = bands[i] > peaks[i] ? bands[i] : Math.max(bands[i], peaks[i] - 0.015);
        }
        for (let i = 0; i < wave.length; i++) {
          const u = i / (wave.length - 1);
          const env = Math.sin(u * Math.PI);
          wave[i] =
            env *
            energyScale *
            (0.45 * Math.sin(u * 18 + t * 6.5) +
              0.30 * Math.cos(u * 31 - t * 9.2) * (0.5 + kick) +
              0.22 * Math.sin(u * 47 + t * 13.0));
        }
      }

      let bass = 0;
      let mid = 0;
      let high = 0;
      for (let i = 0; i < 8; i++) bass += bands[i];
      for (let i = 8; i < 20; i++) mid += bands[i];
      for (let i = 20; i < 32; i++) high += bands[i];
      bass /= 8;
      mid /= 12;
      high /= 12;

      if (bass - prevBass > 0.075 && bass > 0.45) {
        lastBeatPulse = 1.0;
      } else {
        lastBeatPulse *= 0.89;
      }
      prevBass = bass;

      const cx = w / 2;
      const cy = h / 2;
      const minDim = Math.min(w, h);
      const hueBase = (t * 24 + (seed % 360)) % 360;

      if (effectiveViz === 1) {
        // 1. MilkDrop Plasma: Warp feedback + Lissajous chromatic ribbon + shockwave bloom
        feedbackWarp(
          w,
          h,
          1.018 + bass * 0.022 + lastBeatPulse * 0.015,
          Math.sin(t * 0.42) * 0.014,
          0.095,
          Math.cos(t * 0.7) * 1.4,
          Math.sin(t * 0.55) * 1.1
        );

        ctx.save();
        ctx.globalCompositeOperation = 'lighter';

        // Chromatic core plasma halo
        const cg = ctx.createRadialGradient(cx, cy, 4, cx, cy, 70 + bass * 110);
        cg.addColorStop(0, `hsla(${(hueBase + 160) % 360}, 100%, 72%, ${0.22 + lastBeatPulse * 0.25})`);
        cg.addColorStop(0.5, `hsla(${hueBase}, 95%, 56%, 0.14)`);
        cg.addColorStop(1, 'transparent');
        ctx.fillStyle = cg;
        ctx.beginPath();
        ctx.arc(cx, cy, 70 + bass * 110, 0, Math.PI * 2);
        ctx.fill();

        // 3 interlaced phase-shifted MilkDrop waveform rings
        for (let ring = 0; ring < 3; ring++) {
          ctx.beginPath();
          const steps = 108;
          const rBase = minDim * (0.14 + ring * 0.085) + bass * 38;
          const phase = t * (1.2 + ring * 0.45) * (ring % 2 === 0 ? 1 : -1);
          for (let i = 0; i <= steps; i++) {
            const u = i / steps;
            const ang = u * Math.PI * 2 + phase;
            const bi = Math.floor(u * 31);
            const wi = wave[Math.floor(u * (wave.length - 1))];
            const harm =
              Math.sin(ang * (3 + ring * 2) + t * 3.1) * (12 + mid * 28) +
              wi * (28 + bass * 42) +
              bands[bi] * 26;
            const rad = rBase + harm;
            const px = cx + Math.cos(ang) * rad * 1.15;
            const py = cy + Math.sin(ang) * rad * 0.88;
            if (i === 0) ctx.moveTo(px, py);
            else ctx.lineTo(px, py);
          }
          ctx.closePath();
          ctx.strokeStyle = `hsla(${(hueBase + ring * 95) % 360}, 100%, 64%, 0.85)`;
          ctx.lineWidth = ring === 0 ? 2.8 : 2.0;
          ctx.stroke();
        }

        // Lissajous electric ribbon in the center
        ctx.beginPath();
        const aFreq = 3 + Math.sin(t * 0.25) * 0.5;
        const bFreq = 4 + Math.cos(t * 0.2) * 0.5;
        for (let i = 0; i <= 120; i++) {
          const u = (i / 120) * Math.PI * 2;
          const rx = minDim * 0.26 * (0.8 + bass * 0.45);
          const ry = minDim * 0.22 * (0.8 + mid * 0.45);
          const px = cx + Math.sin(u * aFreq + t * 1.8) * rx;
          const py = cy + Math.sin(u * bFreq - t * 1.3) * ry;
          if (i === 0) ctx.moveTo(px, py);
          else ctx.lineTo(px, py);
        }
        ctx.strokeStyle = `hsla(${(hueBase + 180) % 360}, 100%, 74%, 0.65)`;
        ctx.lineWidth = 1.9;
        ctx.stroke();
        ctx.restore();
      } else if (effectiveViz === 2) {
        // 2. Alquimia Fractal: 12-fold mirrored kaleidoscope ribbons + golden counter-rotating mandala
        feedbackWarp(w, h, 1.012 + bass * 0.014, 0.008 * Math.sin(t * 0.5), 0.14);

        ctx.save();
        ctx.globalCompositeOperation = 'lighter';
        const folds = 12;
        ctx.translate(cx, cy);
        for (let f = 0; f < folds; f++) {
          ctx.save();
          ctx.rotate((f / folds) * Math.PI * 2 + t * 0.22);
          if (f % 2 === 1) ctx.scale(1, -1);

          const hue = (hueBase + f * 30) % 360;
          ctx.beginPath();
          const r1 = minDim * (0.09 + bass * 0.12);
          const r2 = minDim * (0.28 + mid * 0.19);
          const r3 = minDim * (0.44 + high * 0.14);
          ctx.moveTo(r1 * 0.5, 0);
          ctx.bezierCurveTo(
            r1,
            Math.sin(t * 2.4 + f * 0.3) * (35 + mid * 55),
            r2,
            Math.cos(t * 1.9 - f * 0.2) * (50 + bass * 65),
            r3,
            Math.sin(t * 3.1) * 28
          );
          ctx.strokeStyle = `hsla(${hue}, 100%, 62%, 0.72)`;
          ctx.lineWidth = 2.0;
          ctx.stroke();

          // Luminous jewel nodes along the petal
          const bx = r2 * 0.85 + Math.sin(t * 2.8) * 18;
          const by = Math.cos(t * 2.1 + f * 0.4) * (22 + bass * 26);
          ctx.fillStyle = `hsla(${(hue + 55) % 360}, 100%, 78%, 0.82)`;
          ctx.beginPath();
          ctx.arc(bx, by, 2.2 + bands[f % 32] * 5.2, 0, Math.PI * 2);
          ctx.fill();
          ctx.restore();
        }

        // Inner breathing lotus ring
        ctx.beginPath();
        for (let i = 0; i <= 72; i++) {
          const a = (i / 72) * Math.PI * 2 - t * 0.85;
          const r = minDim * 0.16 + Math.sin(a * 6 + t * 3.2) * (18 + mid * 30) + bass * 22;
          const px = Math.cos(a) * r;
          const py = Math.sin(a) * r;
          if (i === 0) ctx.moveTo(px, py);
          else ctx.lineTo(px, py);
        }
        ctx.closePath();
        ctx.strokeStyle = `hsla(${(hueBase + 150) % 360}, 100%, 72%, 0.85)`;
        ctx.lineWidth = 2.3;
        ctx.stroke();
        ctx.restore();
      } else if (effectiveViz === 3) {
        // 3. Túnel Hiperespaço: Twisting curved wormhole + volumetric neon ribs + warp star streaks
        feedbackWarp(w, h, 1.032 + bass * 0.025, 0.012 * Math.cos(t * 0.45), 0.18);

        ctx.save();
        ctx.globalCompositeOperation = 'lighter';
        const layers = 20;
        const sides = 12;
        const speed = 0.55 + bass * 0.48;
        for (let k = 0; k < layers; k++) {
          const z = ((k / layers + t * speed) % 1 + 1) % 1;
          const p = z * z;
          const rad = p * (Math.hypot(w, h) * 0.56 + bass * 60);
          if (rad < 5) continue;
          const vx = cx + Math.sin(t * 1.1 + z * 3.6) * (1 - p) * w * 0.20;
          const vy = cy + Math.cos(t * 0.85 + z * 2.9) * (1 - p) * h * 0.18;
          const twist = t * 0.75 + z * 2.4 * Math.sin(t * 0.35);

          ctx.beginPath();
          for (let s = 0; s <= sides; s++) {
            const ang = twist + (s / sides) * Math.PI * 2;
            const bi = (s * 2 + k) % 32;
            const ribMod = 1 + bands[bi] * 0.22 + (s % 2 === 0 ? 0.08 : -0.06);
            const px = vx + Math.cos(ang) * rad * ribMod * 1.12;
            const py = vy + Math.sin(ang) * rad * ribMod * 0.86;
            if (s === 0) ctx.moveTo(px, py);
            else ctx.lineTo(px, py);
          }
          ctx.closePath();
          ctx.strokeStyle = `hsla(${(hueBase + z * 220 + k * 8) % 360}, 100%, 62%, ${Math.min(1, p * 1.3)})`;
          ctx.lineWidth = 1.0 + p * 3.2;
          ctx.stroke();
        }

        // High-speed starlight streaks
        for (let s = 0; s < 36; s++) {
          const ang = s * 2.39996 + t * 0.3;
          const z = ((t * (0.9 + (s % 5) * 0.18 + high * 0.6) + s * 0.19) % 1 + 1) % 1;
          const r0 = z * z * Math.hypot(w, h) * 0.52;
          const r1 = r0 + 14 + z * 42 + bass * 24;
          ctx.strokeStyle = `hsla(${(hueBase + 160 + s * 9) % 360}, 100%, 82%, ${z * 0.8})`;
          ctx.lineWidth = 1.5;
          ctx.beginPath();
          ctx.moveTo(cx + Math.cos(ang) * r0, cy + Math.sin(ang) * r0);
          ctx.lineTo(cx + Math.cos(ang) * r1, cy + Math.sin(ang) * r1);
          ctx.stroke();
        }
        ctx.restore();
      } else if (effectiveViz === 4) {
        // 4. Nebulosa Líquida: Flowing aurora curtains + orbiting plasma gravity wells + stardust streams
        feedbackWarp(w, h, 1.008, Math.sin(t * 0.3) * 0.005, 0.09);

        ctx.save();
        ctx.globalCompositeOperation = 'lighter';
        for (let i = 0; i < 6; i++) {
          const a = t * (0.45 + i * 0.11) + i * 1.047;
          const ox = cx + Math.cos(a * 1.2) * w * (0.16 + 0.12 * Math.sin(t * 0.5 + i));
          const oy = cy + Math.sin(a * 0.9) * h * (0.16 + 0.11 * Math.cos(t * 0.4 + i));
          const r = 60 + bands[(i * 5) % 32] * 95 + bass * 58;
          const g = ctx.createRadialGradient(ox, oy, 2, ox, oy, r);
          const hCol = (hueBase + i * 54) % 360;
          g.addColorStop(0, `hsla(${hCol}, 100%, 68%, 0.28)`);
          g.addColorStop(0.45, `hsla(${(hCol + 42) % 360}, 95%, 52%, 0.12)`);
          g.addColorStop(1, 'transparent');
          ctx.fillStyle = g;
          ctx.beginPath();
          ctx.arc(ox, oy, r, 0, Math.PI * 2);
          ctx.fill();
        }

        // Liquid silk aurora streams
        for (let s = 0; s < 5; s++) {
          ctx.beginPath();
          for (let x = 0; x <= w; x += 6) {
            const nx = x / w;
            const bi = Math.min(31, Math.floor(nx * 31));
            const y =
              cy +
              Math.sin(nx * (4.5 + s * 1.1) + t * (1.4 + s * 0.35)) * (h * 0.16 + mid * 48) +
              Math.cos(nx * 9.5 - t * 2.1 + s * 1.4) * (18 + bands[bi] * 60) +
              (s - 2) * 26;
            if (x === 0) ctx.moveTo(x, y);
            else ctx.lineTo(x, y);
          }
          ctx.strokeStyle = `hsla(${(hueBase + 110 + s * 38) % 360}, 100%, 66%, 0.48)`;
          ctx.lineWidth = 2.4;
          ctx.stroke();
        }
        ctx.restore();
      } else if (effectiveViz === 5) {
        // 5. Espirógrafo Áureo: Persistent glowing hypotrochoid & harmonic rose curves
        feedbackWarp(w, h, 1.006, 0.004, 0.055);

        ctx.save();
        ctx.globalCompositeOperation = 'lighter';
        ctx.translate(cx, cy);
        const R = minDim * (0.28 + bass * 0.09);
        const r = R * (0.27 + 0.14 * Math.sin(t * 0.31));
        const d = R * (0.58 + 0.30 * Math.cos(t * 0.23) + mid * 0.22);

        for (let layer = 0; layer < 2; layer++) {
          const mul = layer === 0 ? 1 : -1;
          ctx.beginPath();
          const steps = 180;
          const kVal = 3.0 + (layer === 0 ? Math.sin(t * 0.18) * 1.5 : Math.cos(t * 0.14) * 2.0);
          for (let i = 0; i <= steps; i++) {
            const th = (i / steps) * Math.PI * 2 * 4 + t * 0.4 * mul;
            const px =
              ((R - r) * Math.cos(th) + d * Math.cos(th * kVal + t * 1.1 * mul)) * 0.72;
            const py =
              ((R - r) * Math.sin(th) - d * Math.sin(th * kVal - t * 0.9 * mul)) * 0.62;
            if (i === 0) ctx.moveTo(px, py);
            else ctx.lineTo(px, py);
          }
          ctx.strokeStyle = `hsla(${(hueBase + layer * 165) % 360}, 100%, 66%, 0.44)`;
          ctx.lineWidth = layer === 0 ? 1.9 : 1.4;
          ctx.stroke();
        }
        ctx.restore();
      } else if (effectiveViz === 6) {
        // 6. Vórtice Caleidoscópio: Exploding 8-sector fractal starburst with rotational echo
        feedbackWarp(w, h, 1.024 + lastBeatPulse * 0.02, 0.024, 0.10);

        ctx.save();
        ctx.globalCompositeOperation = 'lighter';
        ctx.translate(cx, cy);
        const sectors = 8;
        for (let s = 0; s < sectors; s++) {
          ctx.save();
          ctx.rotate((s / sectors) * Math.PI * 2 + t * 0.36);
          if (s % 2 === 1) ctx.scale(1, -1);

          for (let j = 0; j < 4; j++) {
            const bi = (s * 4 + j) % 32;
            const ang = t * (0.9 + j * 0.25) + j * 0.55;
            const dist = minDim * (0.12 + j * 0.095) + bands[bi] * 55 + bass * 28;
            const x = Math.cos(ang * 0.6) * dist;
            const y = Math.sin(ang * 1.1) * dist * 0.52;
            const sz = 10 + bands[bi] * 26 + high * 12;

            ctx.strokeStyle = `hsla(${(hueBase + s * 28 + j * 45) % 360}, 100%, 64%, 0.72)`;
            ctx.lineWidth = 1.8;
            ctx.beginPath();
            ctx.moveTo(x * 0.4, y * 0.4);
            ctx.lineTo(x + sz, y - sz * 0.4);
            ctx.lineTo(x, y + sz * 0.8);
            ctx.closePath();
            ctx.stroke();
          }
          ctx.restore();
        }
        ctx.restore();
      } else if (effectiveViz === 7) {
        // 7. Supernova 3D: Rotating geodesic energy sphere + latitude/longitude aurora + flare beams
        feedbackWarp(w, h, 1.015 + bass * 0.016, 0.004, 0.16);

        ctx.save();
        ctx.globalCompositeOperation = 'lighter';

        const ax = t * 0.52;
        const ay = t * 0.78;
        const ca = Math.cos(ax), sa = Math.sin(ax);
        const cb = Math.cos(ay), sb = Math.sin(ay);
        const radius = minDim * 0.28 + bass * 38 + lastBeatPulse * 24;

        const proj = (x: number, y: number, z: number) => {
          const y1 = y * ca - z * sa;
          const z1 = y * sa + z * ca;
          const x2 = x * cb + z1 * sb;
          const z2 = -x * sb + z1 * cb;
          const persp = 3.2 / (3.2 - z2 * 0.9);
          return { x: cx + x2 * radius * persp, y: cy + y1 * radius * persp, z: z2 };
        };

        // Latitude aurora rings
        for (let lat = -3; lat <= 3; lat++) {
          const phi = (lat / 4) * (Math.PI * 0.48);
          const cr = Math.cos(phi);
          const sy = Math.sin(phi);
          ctx.beginPath();
          for (let i = 0; i <= 36; i++) {
            const th = (i / 36) * Math.PI * 2;
            const bi = (Math.abs(lat) * 4 + i) % 32;
            const disp = 1 + bands[bi] * 0.24 * Math.sin(th * 4 + t * 3.5);
            const pt = proj(Math.cos(th) * cr * disp, sy * disp, Math.sin(th) * cr * disp);
            if (i === 0) ctx.moveTo(pt.x, pt.y);
            else ctx.lineTo(pt.x, pt.y);
          }
          ctx.strokeStyle = `hsla(${(hueBase + (lat + 3) * 32) % 360}, 100%, 64%, 0.65)`;
          ctx.lineWidth = lat === 0 ? 2.6 : 1.7;
          ctx.stroke();
        }

        // Longitude meridian arcs
        for (let lon = 0; lon < 8; lon++) {
          const th = (lon / 8) * Math.PI * 2;
          ctx.beginPath();
          for (let i = 0; i <= 28; i++) {
            const phi = (i / 28) * Math.PI - Math.PI / 2;
            const bi = (lon * 3 + i) % 32;
            const disp = 1 + bands[bi] * 0.18;
            const pt = proj(
              Math.cos(phi) * Math.cos(th) * disp,
              Math.sin(phi) * disp,
              Math.cos(phi) * Math.sin(th) * disp
            );
            if (i === 0) ctx.moveTo(pt.x, pt.y);
            else ctx.lineTo(pt.x, pt.y);
          }
          ctx.strokeStyle = `hsla(${(hueBase + 180 + lon * 22) % 360}, 100%, 68%, 0.55)`;
          ctx.lineWidth = 1.5;
          ctx.stroke();
        }

        // Incandescent core
        const sg = ctx.createRadialGradient(cx, cy, 4, cx, cy, 55 + bass * 42);
        sg.addColorStop(0, '#ffffff');
        sg.addColorStop(0.35, `hsla(${(hueBase + 40) % 360}, 100%, 68%, 0.65)`);
        sg.addColorStop(1, 'transparent');
        ctx.fillStyle = sg;
        ctx.beginPath();
        ctx.arc(cx, cy, 55 + bass * 42, 0, Math.PI * 2);
        ctx.fill();
        ctx.restore();
      } else if (effectiveViz === 8) {
        // 8. Ondas de Seda: 3D perspective undulating silk terrain grid + glowing neon horizon sun
        ctx.fillStyle = '#040412';
        ctx.fillRect(0, 0, w, h);

        // Glowing synthwave horizon sun
        const sunY = h * 0.36;
        const sunR = minDim * 0.22 + bass * 18;
        const sunG = ctx.createLinearGradient(cx, sunY - sunR, cx, sunY + sunR);
        sunG.addColorStop(0, `hsla(${(hueBase + 25) % 360}, 100%, 68%, 0.85)`);
        sunG.addColorStop(1, `hsla(${(hueBase + 315) % 360}, 95%, 52%, 0.15)`);
        ctx.fillStyle = sunG;
        ctx.beginPath();
        ctx.arc(cx, sunY, sunR, 0, Math.PI * 2);
        ctx.fill();

        ctx.save();
        ctx.globalCompositeOperation = 'lighter';
        const rows = 20;
        const cols = 30;
        const horizon = h * 0.38;
        for (let r = rows - 1; r >= 0; r--) {
          const z = (r + 1) / rows;
          const persp = Math.pow(z, 1.55);
          const rowY = horizon + persp * (h * 0.64);
          const spreadW = w * (0.28 + persp * 1.18);
          ctx.beginPath();
          for (let c = 0; c <= cols; c++) {
            const nx = c / cols - 0.5;
            const bi = Math.floor((Math.abs(nx * 2) * 0.65 + (r / rows) * 0.35) * 31) % 32;
            const waveH =
              (Math.sin(nx * 10 + t * 2.4 + r * 0.45) * 0.5 +
                Math.cos(r * 0.55 - t * 3.8 + nx * 6) * 0.5) *
              (28 + bands[bi] * 92 + bass * 38) *
              (0.25 + persp * 0.85);
            const px = cx + nx * spreadW;
            const py = rowY - waveH;
            if (c === 0) ctx.moveTo(px, py);
            else ctx.lineTo(px, py);
          }
          ctx.strokeStyle = `hsla(${(hueBase + r * 11) % 360}, 100%, ${48 + persp * 24}%, ${0.22 + persp * 0.78})`;
          ctx.lineWidth = 1.0 + persp * 1.8;
          ctx.stroke();
        }
        ctx.restore();
      } else if (effectiveViz === 9) {
        // 9. Rede Sináptica: Animated neural constellation graph + bass-triggered electric arcs
        feedbackWarp(w, h, 1.005, 0, 0.14);

        ctx.save();
        ctx.globalCompositeOperation = 'lighter';
        const speedMul = 0.35 + mid * 0.9 + lastBeatPulse * 0.8;
        for (let i = 0; i < nodes.length; i++) {
          const n = nodes[i];
          n.x = (n.x + n.vx * 0.016 * speedMul + 1) % 1;
          n.y = (n.y + n.vy * 0.016 * speedMul + 1) % 1;
        }

        const maxDist = minDim * (0.28 + bass * 0.11);
        for (let i = 0; i < nodes.length; i++) {
          const ax = nodes[i].x * w;
          const ay = nodes[i].y * h;
          for (let j = i + 1; j < nodes.length; j++) {
            const bx = nodes[j].x * w;
            const by = nodes[j].y * h;
            const dx = bx - ax;
            const dy = by - ay;
            const dist = Math.hypot(dx, dy);
            if (dist < maxDist) {
              const strength = 1 - dist / maxDist;
              ctx.strokeStyle = `hsla(${(hueBase + (i + j) * 7) % 360}, 100%, 66%, ${strength * (0.55 + high * 0.45)})`;
              ctx.lineWidth = 0.8 + strength * 2.1;
              ctx.beginPath();
              ctx.moveTo(ax, ay);
              if (strength > 0.45 && lastBeatPulse > 0.25) {
                const mx = (ax + bx) / 2 + Math.sin(t * 25 + i) * 14 * lastBeatPulse;
                const my = (ay + by) / 2 + Math.cos(t * 22 + j) * 14 * lastBeatPulse;
                ctx.lineTo(mx, my);
              }
              ctx.lineTo(bx, by);
              ctx.stroke();
            }
          }
          const nr = 2.6 + bands[i % 32] * 7.5;
          const ng = ctx.createRadialGradient(ax, ay, 0, ax, ay, nr * 2.4);
          ng.addColorStop(0, '#ffffff');
          ng.addColorStop(0.4, `hsla(${(hueBase + i * 11) % 360}, 100%, 66%, 0.8)`);
          ng.addColorStop(1, 'transparent');
          ctx.fillStyle = ng;
          ctx.beginPath();
          ctx.arc(ax, ay, nr * 2.4, 0, Math.PI * 2);
          ctx.fill();
        }
        ctx.restore();
      } else {
        // 10. Corona Solar: Incandescent star sphere + magnetic plasma loops + swirling solar wind
        feedbackWarp(w, h, 1.016 + bass * 0.014, 0.006, 0.14);

        ctx.save();
        ctx.globalCompositeOperation = 'lighter';
        const sunR = minDim * 0.17 + bass * 24 + lastBeatPulse * 14;

        // Magnetic coronal loops arcing out of the star
        for (let l = 0; l < 12; l++) {
          const baseAng = (l / 12) * Math.PI * 2 + t * 0.28;
          const span = 0.28 + 0.12 * Math.sin(t * 1.4 + l);
          const loopH = sunR * (1.45 + bands[(l * 2) % 32] * 1.15 + mid * 0.45);
          const x0 = cx + Math.cos(baseAng - span) * sunR;
          const y0 = cy + Math.sin(baseAng - span) * sunR;
          const x1 = cx + Math.cos(baseAng + span) * sunR;
          const y1 = cy + Math.sin(baseAng + span) * sunR;
          const cx0 = cx + Math.cos(baseAng - span * 0.4) * loopH;
          const cy0 = cy + Math.sin(baseAng - span * 0.4) * loopH;
          const cx1 = cx + Math.cos(baseAng + span * 0.4) * loopH;
          const cy1 = cy + Math.sin(baseAng + span * 0.4) * loopH;

          ctx.beginPath();
          ctx.moveTo(x0, y0);
          ctx.bezierCurveTo(cx0, cy0, cx1, cy1, x1, y1);
          ctx.strokeStyle = `hsla(${(14 + l * 4 + Math.sin(t) * 16) % 360}, 100%, 60%, 0.72)`;
          ctx.lineWidth = 2.0 + bands[(l * 2) % 32] * 3.0;
          ctx.stroke();
        }

        // Swirling plasma dust rings
        for (let i = 0; i < 42; i++) {
          const u = i / 42;
          const ang = u * Math.PI * 2 * 2 + t * (0.7 + (i % 4) * 0.18);
          const rr = sunR * (1.4 + (i % 5) * 0.34) + Math.sin(t * 3 + i) * 18;
          const px = cx + Math.cos(ang) * rr * 1.24;
          const py = cy + Math.sin(ang) * rr * 0.78;
          ctx.fillStyle = `hsla(${36 + (i % 5) * 9}, 100%, 72%, ${0.5 + high * 0.45})`;
          ctx.beginPath();
          ctx.arc(px, py, 1.8 + (i % 3) * 1.2, 0, Math.PI * 2);
          ctx.fill();
        }

        // Blazing star photosphere
        const core = ctx.createRadialGradient(cx, cy, 4, cx, cy, sunR * 1.45);
        core.addColorStop(0, '#fffbe6');
        core.addColorStop(0.45, 'rgba(255, 165, 30, 0.92)');
        core.addColorStop(0.75, 'rgba(255, 65, 12, 0.45)');
        core.addColorStop(1, 'transparent');
        ctx.fillStyle = core;
        ctx.beginPath();
        ctx.arc(cx, cy, sunR * 1.45, 0, Math.PI * 2);
        ctx.fill();
        ctx.restore();
      }

      snapshotFeedback(w, h);
      raf = window.requestAnimationFrame(draw);
    };

    raf = window.requestAnimationFrame(draw);
    return () => window.cancelAnimationFrame(raf);
  }, [audioElement, isPlaying, activeRadio?.name, activeTrack?.title, effectiveViz]);

  const timeHm = useMemo(
    () => `${String(now.getHours()).padStart(2, '0')}:${String(now.getMinutes()).padStart(2, '0')}`,
    [now]
  );
  const timeSec = useMemo(() => `:${String(now.getSeconds()).padStart(2, '0')}`, [now]);
  const dateText = useMemo(() => formatPtDate(now), [now]);

  const wxDesc = weatherData
    ? describeWeatherCode(weatherData.current.weatherCode, weatherData.current.isDay)
    : null;
  const cityShort = formatWeatherLocationShort(weatherData?.location ?? weatherLocation);
  const todayDaily = weatherData?.daily?.[0];

  const hasLyrics = Boolean(!activeRadio && lyrics && lyrics.length > 0);
  const prevLine = hasLyrics && activeLyricIndex > 0 ? lyrics![activeLyricIndex - 1]?.text : '';
  const currLine =
    hasLyrics && activeLyricIndex >= 0
      ? lyrics![activeLyricIndex]?.text
      : hasLyrics
      ? 'Aguardando a letra...'
      : '';
  const nextLine =
    hasLyrics && activeLyricIndex + 1 < (lyrics?.length ?? 0)
      ? lyrics![activeLyricIndex + 1]?.text
      : '';

  const mainTitle = activeRadio?.name || activeTrack?.title || 'Protetor de Tela K PLAYER';
  const subTitle = activeRadio
    ? 'Rádio Online · Ao vivo'
    : activeTrack?.artist || (isPlaying ? 'Tocando música' : 'Modo visualização WMP');

  return (
    <div
      onClick={onExit}
      className="absolute inset-0 z-40 overflow-hidden select-none cursor-pointer bg-[#04060d]"
    >
      {/* Fullscreen WMP Visualizer Canvas */}
      <canvas ref={canvasRef} className="absolute inset-0 w-full h-full block" />

      {/* Subtle dark vignette for crisp text readability over bright visualizers */}
      <div
        className="absolute inset-0 pointer-events-none"
        style={{
          background:
            'radial-gradient(ellipse at center, rgba(4,6,14,0.10) 20%, rgba(4,6,14,0.58) 100%)',
        }}
      />

      {/* Overlay Content Layer */}
      <div className="relative z-10 w-full h-full flex flex-col justify-between p-4 @min-[540px]:p-5">
        {/* Top: Clock + Date + Open-Meteo Weather Card */}
        {showClockWeather ? (
          <div
            onClick={(e) => e.stopPropagation()}
            style={{
              backgroundColor: 'rgba(8, 12, 22, 0.66)',
              border: `1px solid ${rgbToRgba(theme.accent, 0.32)}`,
              backdropFilter: 'blur(10px)',
            }}
            className="rounded-2xl px-4 py-3 flex items-center justify-between gap-4 shadow-lg"
          >
            <div className="min-w-0">
              <div className="flex items-baseline gap-1">
                <span
                  style={{ color: theme.text }}
                  className="text-[36px] @min-[540px]:text-[44px] font-black leading-none tracking-tight tabular-nums"
                >
                  {timeHm}
                </span>
                <span
                  style={{ color: theme.accent }}
                  className="text-[16px] @min-[540px]:text-[18px] font-bold tabular-nums"
                >
                  {timeSec}
                </span>
              </div>
              <div style={{ color: theme.muted }} className="text-[13px] font-semibold mt-1 truncate">
                {dateText}
              </div>
            </div>

            <div className="h-12 w-px bg-white/15 shrink-0" />

            <div className="min-w-0 text-right flex-1">
              {weatherData ? (
                <>
                  <div className="flex items-baseline justify-end gap-2">
                    <span
                      style={{ color: theme.accent }}
                      className="text-[28px] @min-[540px]:text-[34px] font-black leading-none tabular-nums"
                    >
                      {Math.round(weatherData.current.temp)}°C
                    </span>
                    <span style={{ color: theme.text }} className="text-[13.5px] font-bold truncate">
                      {wxDesc?.label ?? 'Clima ao vivo'}
                    </span>
                  </div>
                  <div style={{ color: theme.muted }} className="text-[12px] font-medium mt-1 truncate">
                    {cityShort || 'Localização atual'}
                    {todayDaily
                      ? ` · Mín ${Math.round(todayDaily.tempMin)}° / Máx ${Math.round(todayDaily.tempMax)}°`
                      : ''}
                  </div>
                </>
              ) : (
                <>
                  <div style={{ color: theme.text }} className="text-[14px] font-bold">
                    Clima Open-Meteo
                  </div>
                  <div style={{ color: theme.muted }} className="text-[11.5px] mt-0.5">
                    Configure sua cidade no botão X
                  </div>
                </>
              )}
            </div>
          </div>
        ) : (
          <div />
        )}

        {/* Center: Synchronized Lyrics over the Live Visualizer */}
        {showLyrics && hasLyrics ? (
          <div
            onClick={(e) => e.stopPropagation()}
            style={{
              backgroundColor: 'rgba(6, 9, 18, 0.56)',
              border: '1px solid rgba(255,255,255,0.12)',
              backdropFilter: 'blur(8px)',
            }}
            className="my-auto rounded-2xl px-5 py-4 text-center space-y-2.5 max-w-[92%] mx-auto w-full"
          >
            {prevLine && (
              <div style={{ color: theme.muted }} className="text-[13.5px] font-medium opacity-75 truncate">
                {prevLine}
              </div>
            )}
            <div
              style={{
                backgroundColor: rgbToRgba(theme.accent, 0.2),
                color: theme.text,
                textShadow: `0 0 18px ${rgbToRgba(theme.accent, 0.55)}`,
              }}
              className="px-4 py-2 rounded-xl text-[18px] @min-[540px]:text-[21px] font-extrabold leading-snug"
            >
              {currLine}
            </div>
            {nextLine && (
              <div style={{ color: theme.muted }} className="text-[13.5px] font-medium opacity-75 truncate">
                {nextLine}
              </div>
            )}
          </div>
        ) : (
          <div className="flex-1" />
        )}

        {/* Bottom: Controls Hint + Now-Playing Strip */}
        <div className="space-y-2">
          {hintVisible && (
            <div
              onClick={(e) => e.stopPropagation()}
              className="flex flex-wrap items-center justify-center gap-1.5"
            >
              <button
                type="button"
                onClick={() => {
                  onCycleViz(1);
                  flashHint();
                }}
                style={{
                  backgroundColor: 'rgba(10,14,24,0.82)',
                  border: `1px solid ${rgbToRgba(theme.accent, 0.4)}`,
                  color: theme.accent,
                }}
                className="inline-flex items-center gap-1 px-2.5 py-1 rounded-lg text-[11px] font-bold cursor-pointer"
              >
                <R36SButtonIcon btn="L1" theme={theme} size={14} />
                <R36SButtonIcon btn="R1" theme={theme} size={14} />
                <span>Visualizador</span>
              </button>
              <button
                type="button"
                onClick={() => {
                  onToggleLyrics();
                  flashHint();
                }}
                style={{
                  backgroundColor: 'rgba(10,14,24,0.82)',
                  border: '1px solid rgba(255,255,255,0.16)',
                  color: showLyrics ? theme.accent : theme.muted,
                }}
                className="inline-flex items-center gap-1.5 px-2.5 py-1 rounded-lg text-[11px] font-bold cursor-pointer"
              >
                <R36SButtonIcon btn="X" theme={theme} size={14} />
                <span>Letras {showLyrics ? 'ON' : 'OFF'}</span>
              </button>
              <button
                type="button"
                onClick={() => {
                  onToggleClockWeather();
                  flashHint();
                }}
                style={{
                  backgroundColor: 'rgba(10,14,24,0.82)',
                  border: '1px solid rgba(255,255,255,0.16)',
                  color: showClockWeather ? theme.accent : theme.muted,
                }}
                className="inline-flex items-center gap-1.5 px-2.5 py-1 rounded-lg text-[11px] font-bold cursor-pointer"
              >
                <R36SButtonIcon btn="Y" theme={theme} size={14} />
                <span>Relógio/Clima {showClockWeather ? 'ON' : 'OFF'}</span>
              </button>
              <button
                type="button"
                onClick={onExit}
                style={{
                  backgroundColor: 'rgba(10,14,24,0.82)',
                  border: '1px solid rgba(255,255,255,0.16)',
                  color: theme.text,
                }}
                className="px-2.5 py-1 rounded-lg text-[11px] font-bold cursor-pointer"
              >
                Sair
              </button>
            </div>
          )}

          <div
            onClick={(e) => {
              e.stopPropagation();
              flashHint();
            }}
            style={{
              backgroundColor: 'rgba(8, 12, 22, 0.78)',
              border: `1px solid ${rgbToRgba(theme.accent, 0.3)}`,
              backdropFilter: 'blur(10px)',
            }}
            className="rounded-2xl px-4 py-2.5 flex items-center justify-between gap-3"
          >
            <div className="flex items-center gap-3 min-w-0">
              {/* Mini live equalizer icon */}
              <div className="flex items-end gap-[3px] h-6 shrink-0">
                {[0, 1, 2, 3].map((idx) => (
                  <span
                    key={idx}
                    style={{
                      backgroundColor: theme.accent,
                      height: isPlaying ? `${45 + ((idx * 17 + now.getSeconds() * 23) % 55)}%` : '24%',
                    }}
                    className="w-[3.5px] rounded-full transition-all duration-200"
                  />
                ))}
              </div>
              <div className="min-w-0">
                <div style={{ color: theme.text }} className="text-[14.5px] font-extrabold truncate">
                  {mainTitle}
                </div>
                <div style={{ color: theme.muted }} className="text-[11.5px] font-medium truncate">
                  {subTitle}
                </div>
              </div>
            </div>

            <button
              type="button"
              onClick={(e) => {
                e.stopPropagation();
                onCycleViz(1);
                flashHint();
              }}
              style={{
                backgroundColor: rgbToRgba(theme.accent, 0.16),
                color: theme.accent,
                border: `1px solid ${rgbToRgba(theme.accent, 0.35)}`,
              }}
              className="px-3 py-1 rounded-lg text-[11px] font-extrabold shrink-0 cursor-pointer"
            >
              {effectiveViz}/10 · {SCREENSAVER_VIZ_LABELS[effectiveViz]}
            </button>
          </div>
        </div>
      </div>
    </div>
  );
};
