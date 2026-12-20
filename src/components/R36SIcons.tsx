import React, { useEffect, useState } from 'react';
import type { KpTheme } from '../themes';

// Exact theme -> sprite sheet row mapping from source/sprites.h
export const KP_SPRITE_THEME_ROWS = [3, 0, 1, 2, 4, 5, 6] as const;

export function parseRgb(rgb: string): [number, number, number] {
  const m = rgb.match(/\d+/g);
  if (!m || m.length < 3) return [29, 185, 84];
  return [Number(m[0]), Number(m[1]), Number(m[2])];
}

export function rgbToRgba(rgb: string, alpha: number): string {
  const [r, g, b] = parseRgb(rgb);
  return `rgba(${r}, ${g}, ${b}, ${alpha})`;
}

export function mixRgb(rgbA: string, rgbB: string, t: number): string {
  const clamped = Math.max(0, Math.min(1, t));
  const [r1, g1, b1] = parseRgb(rgbA);
  const [r2, g2, b2] = parseRgb(rgbB);
  const r = Math.round(r1 + (r2 - r1) * clamped);
  const g = Math.round(g1 + (g2 - g1) * clamped);
  const b = Math.round(b1 + (b2 - b1) * clamped);
  return `rgb(${r}, ${g}, ${b})`;
}

export function themeHairline(theme: KpTheme): string {
  const s = theme.uiStyle ?? 'original';
  if (s === 'editorial') return 'rgba(18, 21, 28, 0.10)';
  if (s === 'blade') return 'rgba(255, 255, 255, 0.08)';
  if (s === 'hifi') return 'rgba(245, 239, 228, 0.10)';
  if (s === 'cinema') return 'rgba(255, 255, 255, 0.10)';
  return mixRgb(theme.panel, theme.text, 0.1);
}

export function modernPanelStyle(theme: KpTheme, radius = 16): React.CSSProperties {
  const s = theme.uiStyle ?? 'original';
  if (s === 'blade') {
    return {
      borderRadius: Math.min(radius, 10),
      border: `1px solid ${themeHairline(theme)}`,
      background: theme.panel,
    };
  }
  if (s === 'hifi') {
    return {
      borderRadius: Math.min(radius, 6),
      border: `1px solid ${themeHairline(theme)}`,
      background: theme.panel,
    };
  }
  if (s === 'editorial') {
    return {
      borderRadius: Math.min(radius, 8),
      border: `1px solid ${themeHairline(theme)}`,
      background: theme.panel,
    };
  }
  if (s === 'cinema') {
    return {
      borderRadius: Math.min(radius, 12),
      border: `1px solid ${themeHairline(theme)}`,
      background: rgbToRgba(theme.panel, 0.78),
      backdropFilter: 'blur(14px)',
    };
  }
  return {
    borderRadius: radius,
    border: `1px solid ${themeHairline(theme)}`,
    background: `linear-gradient(180deg, ${mixRgb(theme.panel, theme.text, 0.035)} 0%, ${theme.panel} 100%)`,
  };
}

export function modernCardStyle(
  theme: KpTheme,
  focus: boolean,
  radius = 10,
  baseColor?: string
): React.CSSProperties {
  const base = baseColor ?? theme.panel;
  const s = theme.uiStyle ?? 'original';
  if (s === 'blade' || s === 'hifi' || s === 'editorial' || s === 'cinema') {
    const r = s === 'hifi' ? Math.min(radius, 6) : s === 'editorial' ? Math.min(radius, 8) : s === 'blade' ? Math.min(radius, 10) : Math.min(radius, 12);
    const isCinema = s === 'cinema';
    if (focus) {
      return {
        borderRadius: r,
        border: `1.5px solid ${theme.accent}`,
        backgroundColor: isCinema ? rgbToRgba(theme.elevated, 0.9) : mixRgb(theme.elevated, theme.accent, 0.1),
        ...(isCinema ? { backdropFilter: 'blur(12px)' } : {}),
      };
    }
    return {
      borderRadius: r,
      border: `1px solid ${themeHairline(theme)}`,
      backgroundColor: isCinema ? rgbToRgba(base, 0.78) : base,
      ...(isCinema ? { backdropFilter: 'blur(12px)' } : {}),
    };
  }
  if (focus) {
    return {
      borderRadius: radius,
      border: `2px solid ${theme.accent}`,
      backgroundColor: mixRgb(theme.elevated, theme.accent, 0.09),
      boxShadow: `0 0 14px ${rgbToRgba(theme.accent, 0.32)}`,
    };
  }
  return {
    borderRadius: radius,
    border: `1px solid ${mixRgb(base, theme.text, 0.08)}`,
    backgroundColor: base,
  };
}

export function modernPillStyle(theme: KpTheme, active: boolean): React.CSSProperties {
  const s = theme.uiStyle ?? 'original';
  const radius = s === 'hifi' ? 6 : s === 'editorial' ? 8 : s === 'blade' ? 8 : s === 'cinema' ? 10 : 9999;
  if (active) {
    return {
      borderRadius: radius,
      backgroundColor: theme.accent,
      color: theme.accentFg ?? theme.bg,
      border: `1px solid ${theme.accent}`,
      boxShadow: s === 'original' ? `0 0 10px ${rgbToRgba(theme.accent, 0.35)}` : undefined,
    };
  }
  return {
    borderRadius: radius,
    backgroundColor: s === 'cinema' ? rgbToRgba(theme.elevated, 0.85) : theme.elevated,
    color: theme.muted,
    border: s !== 'original' ? `1px solid ${themeHairline(theme)}` : undefined,
  };
}

export function ModernBackdrop({ theme, artUrl }: { theme: KpTheme; artUrl?: string }) {
  const s = theme.uiStyle ?? 'original';
  if (s === 'blade' || s === 'hifi' || s === 'editorial') {
    return (
      <div
        className="absolute inset-0 pointer-events-none overflow-hidden"
        style={{ backgroundColor: theme.bg }}
      />
    );
  }
  if (s === 'cinema') {
    const bgArt = artUrl || '/assets/previews/album_midnight.jpg';
    return (
      <div
        className="absolute inset-0 pointer-events-none overflow-hidden"
        style={{ backgroundColor: theme.bg }}
      >
        <div
          className="absolute inset-0"
          style={{
            backgroundImage: `url(${bgArt})`,
            backgroundSize: 'cover',
            backgroundPosition: 'center',
            filter: 'blur(26px) saturate(1.15) brightness(0.32)',
            transform: 'scale(1.12)',
          }}
        />
      </div>
    );
  }
  return (
    <div
      className="absolute inset-0 pointer-events-none overflow-hidden"
      style={{
        backgroundColor: theme.bg,
        backgroundImage: `radial-gradient(ellipse 85% 65% at 0% 0%, ${rgbToRgba(theme.accent, 0.21)} 0%, transparent 72%), radial-gradient(ellipse 60% 50% at 100% 100%, ${rgbToRgba(theme.accent, 0.12)} 0%, transparent 70%)`,
      }}
    >
      <div
        className="absolute -top-12 left-[14%] w-48 h-48 rounded-full blur-3xl kp-orb-drift"
        style={{ backgroundColor: rgbToRgba(theme.accent, 0.14) }}
      />
      <div
        className="absolute -bottom-16 right-[10%] w-56 h-56 rounded-full blur-3xl kp-orb-drift-rev"
        style={{ backgroundColor: rgbToRgba(theme.accent, 0.11) }}
      />
    </div>
  );
}

const SHEET_META = {
  controles: { url: '/sprites/controles.png', cols: 17, rows: 7 },
  categorias: { url: '/sprites/categorias.png', cols: 6, rows: 7 },
  botoes: { url: '/sprites/botoes.png', cols: 15, rows: 7 },
} as const;

export function KpSprite({
  sheet,
  col,
  themeIndex = 0,
  size = 24,
  className = '',
}: {
  sheet: keyof typeof SHEET_META;
  col: number;
  themeIndex?: number;
  size?: number;
  className?: string;
}) {
  const meta = SHEET_META[sheet];
  // Extended themes (7..17) map cleanly onto the dark/light sprite rows
  const row =
    themeIndex < KP_SPRITE_THEME_ROWS.length
      ? KP_SPRITE_THEME_ROWS[themeIndex]
      : themeIndex === 12
      ? 2
      : themeIndex === 16
      ? 1
      : 0;
  return (
    <span
      aria-hidden="true"
      className={`block shrink-0 select-none ${className}`}
      style={{
        width: size,
        height: size,
        backgroundImage: `url(${meta.url})`,
        backgroundRepeat: 'no-repeat',
        backgroundSize: `${meta.cols * size}px ${meta.rows * size}px`,
        backgroundPosition: `-${col * size}px -${row * size}px`,
      }}
    />
  );
}

export function KPlayerLogo({ theme, size = 76 }: { theme: KpTheme; size?: number }) {
  return (
    <div
      style={{
        width: size,
        height: size,
        borderRadius: Math.round(size * 0.29),
        backgroundColor: theme.accent,
        color: theme.bg,
        boxShadow: `0 0 24px ${rgbToRgba(theme.accent, 0.44)}`,
      }}
      className="flex items-center justify-center font-extrabold tracking-tight select-none shrink-0"
    >
      <span style={{ fontSize: Math.round(size * 0.56), lineHeight: 1 }} className="translate-x-[1px]">
        K
      </span>
      <svg
        width={Math.round(size * 0.26)}
        height={Math.round(size * 0.26)}
        viewBox="0 0 20 20"
        fill="currentColor"
        className="ml-0.5 shrink-0"
      >
        <path d="M4.2 2.9C4.2 2.2 5 1.8 5.6 2.2L16.6 9.1C17.2 9.5 17.2 10.5 16.6 10.9L5.6 17.8C5 18.2 4.2 17.8 4.2 17.1V2.9Z" />
      </svg>
    </div>
  );
}

export function TileArrow({ color, size = 11 }: { color: string; size?: number }) {
  return (
    <svg
      width={size}
      height={size}
      viewBox="0 0 12 12"
      fill="none"
      className="shrink-0"
      aria-hidden="true"
    >
      <path
        d="M2 10L10 2M4 2H10V8"
        stroke={color}
        strokeWidth="1.8"
        strokeLinecap="round"
        strokeLinejoin="round"
      />
    </svg>
  );
}

export function PlayDisc({
  theme,
  size = 44,
  playing = false,
  onClick,
  title,
}: {
  theme: KpTheme;
  size?: number;
  playing?: boolean;
  onClick?: () => void;
  title?: string;
}) {
  const iconSize = Math.round(size * 0.48);
  return (
    <button
      type="button"
      title={title}
      onClick={onClick}
      style={{
        width: size,
        height: size,
        backgroundColor: theme.accent,
        color: theme.bg,
        boxShadow: `0 0 ${size >= 38 ? 18 : 12}px ${rgbToRgba(theme.accent, 0.45)}`,
      }}
      className="rounded-full flex items-center justify-center shrink-0 cursor-pointer hover:brightness-110 active:scale-95 transition-transform"
    >
      {playing ? (
        <svg width={iconSize} height={iconSize} viewBox="0 0 20 20" fill="currentColor" className="block">
          <rect x="4.6" y="3.2" width="3.8" height="13.6" rx="1.6" />
          <rect x="11.6" y="3.2" width="3.8" height="13.6" rx="1.6" />
        </svg>
      ) : (
        <svg width={iconSize} height={iconSize} viewBox="0 0 20 20" fill="currentColor" className="block">
          <path d="M6.4 3.6C6.4 2.9 7.2 2.5 7.8 2.9L16.7 9.1C17.2 9.5 17.2 10.5 16.7 10.9L7.8 17.1C7.2 17.5 6.4 17.1 6.4 16.4V3.6Z" />
        </svg>
      )}
    </button>
  );
}

export function TransportSkipButton({
  theme,
  direction,
  size = 24,
  onClick,
  title,
}: {
  theme: KpTheme;
  direction: 'prev' | 'next';
  size?: number;
  onClick?: () => void;
  title?: string;
}) {
  const iconSize = Math.round(size * 0.56);
  return (
    <button
      type="button"
      title={title}
      onClick={onClick}
      style={{
        width: size,
        height: size,
        backgroundColor: mixRgb(theme.elevated, theme.text, 0.06),
        color: theme.text,
        border: `1px solid ${mixRgb(theme.panel, theme.text, 0.09)}`,
      }}
      className="rounded-full flex items-center justify-center shrink-0 cursor-pointer hover:brightness-125 active:scale-95 transition-all"
    >
      <svg width={iconSize} height={iconSize} viewBox="0 0 20 20" fill="currentColor" className="block">
        {direction === 'prev' ? (
          <>
            <rect x="3.5" y="4" width="2.4" height="12" rx="1.2" />
            <path d="M16.2 4.6C16.2 3.9 15.4 3.5 14.8 3.9L7.4 9.1C6.9 9.5 6.9 10.5 7.4 10.9L14.8 16.1C15.4 16.5 16.2 16.1 16.2 15.4V4.6Z" />
          </>
        ) : (
          <>
            <rect x="14.1" y="4" width="2.4" height="12" rx="1.2" />
            <path d="M3.8 4.6C3.8 3.9 4.6 3.5 5.2 3.9L12.6 9.1C13.1 9.5 13.1 10.5 12.6 10.9L5.2 16.1C4.6 16.5 3.8 16.1 3.8 15.4V4.6Z" />
          </>
        )}
      </svg>
    </button>
  );
}

export function AudioVisualizer({
  theme,
  bars = 34,
  active = false,
  width = 200,
  height = 14,
}: {
  theme: KpTheme;
  bars?: number;
  active?: boolean;
  width?: number;
  height?: number;
}) {
  const [tick, setTick] = useState(0);

  useEffect(() => {
    if (!active) return;
    let raf = 0;
    const loop = (now: number) => {
      setTick(now / 1000);
      raf = requestAnimationFrame(loop);
    };
    raf = requestAnimationFrame(loop);
    return () => cancelAnimationFrame(raf);
  }, [active]);

  const gap = 2;
  const barW = Math.max(2, Math.floor((width - gap * (bars - 1)) / bars));

  return (
    <div
      style={{ width, height, gap }}
      className="flex items-end shrink-0"
      aria-hidden="true"
    >
      {Array.from({ length: bars }, (_, i) => {
        let v = 0.1;
        if (active) {
          v =
            0.22 +
            0.5 *
              Math.abs(Math.sin(tick * 2.4 + i * 0.55)) *
              (0.6 + 0.4 * Math.sin(tick * 1.1 + i * 0.13)) +
            0.18 * Math.abs(Math.sin(tick * 5.3 + i * 1.7));
          if (v > 1) v = 1;
        }
        const bh = Math.max(2, Math.round(v * height));
        const op = active ? 0.35 + v * 0.65 : 0.38;
        return (
          <span
            key={i}
            style={{
              width: barW,
              height: bh,
              borderRadius: barW >= 4 ? 2 : 1,
              backgroundColor: rgbToRgba(theme.accent, op),
            }}
          />
        );
      })}
    </div>
  );
}

export function VinylArt({
  theme,
  size = 124,
  coverUrl,
  spinning = false,
  pulse = false,
  centerLogoUrl,
}: {
  theme: KpTheme;
  size?: number;
  coverUrl?: string;
  spinning?: boolean;
  pulse?: boolean;
  centerLogoUrl?: string;
}) {
  if (coverUrl) {
    return (
      <div
        style={{
          width: size,
          height: size,
          borderRadius: 10,
          boxShadow: `0 0 18px ${rgbToRgba(theme.accent, 0.35)}`,
        }}
        className="overflow-hidden shrink-0"
      >
        <img
          src={coverUrl}
          alt="Cover"
          className="w-full h-full object-cover"
        />
      </div>
    );
  }

  const labelSize = Math.round(size * 0.33);
  const spindleSize = Math.max(5, Math.round(labelSize * 0.24));
  const discColor = mixRgb(theme.bg, theme.panel, 0.65);
  const grooveColor = mixRgb(theme.bg, theme.text, 0.12);

  return (
    <div
      style={{ width: size, height: size }}
      className="relative flex items-center justify-center shrink-0"
    >
      {pulse && (
        <>
          <span
            style={{ borderColor: theme.accent }}
            className="absolute inset-0 rounded-full border-2 kp-pulse-ring pointer-events-none"
          />
          <span
            style={{ borderColor: theme.accent, animationDelay: '0.9s' }}
            className="absolute inset-0 rounded-full border-2 kp-pulse-ring pointer-events-none"
          />
        </>
      )}
      <div
        style={{
          width: size,
          height: size,
          backgroundColor: discColor,
          boxShadow: `0 0 16px ${rgbToRgba(theme.accent, 0.32)}`,
          backgroundImage: `repeating-radial-gradient(circle at center, transparent 0px, transparent 3px, ${grooveColor} 3.5px, transparent 4.5px)`,
        }}
        className={`relative rounded-full flex items-center justify-center overflow-hidden ${
          spinning ? 'kp-spin-slow' : ''
        }`}
      >
        {/* Two opposite faint light reflection wedges */}
        <div
          className="absolute inset-0 rounded-full pointer-events-none"
          style={{
            background: `conic-gradient(from 25deg, transparent 0deg, ${rgbToRgba(
              theme.text,
              0.09
            )} 20deg, transparent 44deg, transparent 180deg, ${rgbToRgba(
              theme.text,
              0.09
            )} 200deg, transparent 224deg)`,
          }}
        />
        {/* Center label */}
        {centerLogoUrl ? (
          <div
            style={{
              width: Math.round(size * 0.46),
              height: Math.round(size * 0.46),
              backgroundColor: theme.text,
              border: `2px solid ${theme.accent}`,
            }}
            className="relative z-10 rounded-full flex items-center justify-center overflow-hidden p-1.5"
          >
            <img
              src={centerLogoUrl}
              alt=""
              className="w-full h-full object-contain"
              onError={(e) => {
                (e.currentTarget as HTMLImageElement).style.display = 'none';
              }}
            />
          </div>
        ) : (
          <div
            style={{
              width: labelSize,
              height: labelSize,
              backgroundColor: theme.accent,
              boxShadow: `inset 0 0 0 2px ${mixRgb(theme.accent, theme.text, 0.25)}`,
            }}
            className="relative z-10 rounded-full flex items-center justify-center"
          >
            <span
              style={{
                width: spindleSize,
                height: spindleSize,
                backgroundColor: theme.bg,
              }}
              className="rounded-full"
            />
          </div>
        )}
      </div>
    </div>
  );
}

export function KpCardIcon({
  kind,
  color,
  bg,
  size = 28,
}: {
  kind: 'music' | 'video' | 'folder' | 'radio' | 'iptv' | 'football' | 'youtube';
  color: string;
  bg: string;
  size?: number;
}) {
  if (kind === 'music') {
    return (
      <svg width={size} height={size} viewBox="0 0 28 28" fill="none">
        <path
          d="M5 16V14C5 9.03 9.03 5 14 5C18.97 5 23 9.03 23 14V16"
          stroke={color}
          strokeWidth="3.2"
          strokeLinecap="round"
        />
        <rect x="3" y="14" width="6" height="10" rx="2.5" fill={color} />
        <rect x="19" y="14" width="6" height="10" rx="2.5" fill={color} />
      </svg>
    );
  }
  if (kind === 'video' || kind === 'youtube') {
    return (
      <svg width={size} height={size} viewBox="0 0 28 28" fill="none">
        <rect x="2" y="3" width="24" height="22" rx="4" fill={color} />
        <rect x="5" y="7" width="18" height="14" rx="1.5" fill={bg} />
        <polygon points="11.5,10 19,14 11.5,18" fill={color} />
      </svg>
    );
  }
  if (kind === 'folder') {
    return (
      <svg width={size} height={size} viewBox="0 0 28 28" fill="none">
        <path
          d="M3 8.5C3 6.84 4.34 5.5 6 5.5H11.5L14 8.5H22C23.66 8.5 25 9.84 25 11.5V20.5C25 22.16 23.66 23.5 22 23.5H6C4.34 23.5 3 22.16 3 20.5V8.5Z"
          fill={color}
        />
      </svg>
    );
  }
  if (kind === 'radio') {
    return (
      <svg width={size} height={size} viewBox="0 0 28 28" fill="none">
        <circle cx="14" cy="15" r="4" fill={color} />
        <path d="M8.5 10.5C6.5 12.8 6.5 17.2 8.5 19.5" stroke={color} strokeWidth="2.4" strokeLinecap="round" />
        <path d="M19.5 10.5C21.5 12.8 21.5 17.2 19.5 19.5" stroke={color} strokeWidth="2.4" strokeLinecap="round" />
        <path d="M5 7.5C1.8 11.5 1.8 18.5 5 22.5" stroke={color} strokeWidth="2.2" strokeLinecap="round" />
        <path d="M23 7.5C26.2 11.5 26.2 18.5 23 22.5" stroke={color} strokeWidth="2.2" strokeLinecap="round" />
      </svg>
    );
  }
  if (kind === 'iptv') {
    return (
      <svg width={size} height={size} viewBox="0 0 28 28" fill="none">
        <rect x="2" y="5" width="24" height="17" rx="3.5" fill={color} />
        <rect x="5" y="8" width="18" height="11" rx="1.5" fill={bg} />
        <polygon points="11.5,10.5 18.5,13.5 11.5,16.5" fill={color} />
        <rect x="9" y="24" width="10" height="2" rx="1" fill={color} />
      </svg>
    );
  }
  return (
    <svg width={size} height={size} viewBox="0 0 28 28" fill="none">
      <circle cx="14" cy="14" r="11" stroke={color} strokeWidth="2.6" />
      <polygon points="14,7.5 18.5,11 16.8,16.8 11.2,16.8 9.5,11" fill={color} />
    </svg>
  );
}

const BUTTON_SPRITE_COL: Record<string, number> = {
  DIR: 0,
  A: 1,
  B: 2,
  X: 3,
  Y: 4,
  FN: 5,
  SELECT: 6,
  START: 7,
  L1: 10,
  R1: 12,
};

void BUTTON_SPRITE_COL;

export function R36SButtonIcon({
  btn,
  theme,
  size = 16,
  swapAb = false,
}: {
  btn: string;
  theme: KpTheme;
  size?: number;
  swapAb?: boolean;
}) {
  const raw = btn.toUpperCase();
  const key = swapAb ? (raw === 'A' ? 'B' : raw === 'B' ? 'A' : raw) : raw;
  const fill = rgbToRgba(theme.elevated, 0.95);
  const stroke = rgbToRgba(theme.text, 0.32);

  if (key === 'DIR' || key === 'DPAD') {
    return (
      <svg
        width={size}
        height={size}
        viewBox="0 0 20 20"
        fill="none"
        aria-label="Direcional"
        className="shrink-0"
      >
        <path
          d="M7.5 2.5H12.5V7.5H17.5V12.5H12.5V17.5H7.5V12.5H2.5V7.5H7.5V2.5Z"
          fill={fill}
          stroke={stroke}
          strokeWidth="1.2"
          strokeLinejoin="round"
        />
        <circle cx="10" cy="10" r="1.7" fill={rgbToRgba(theme.muted, 0.65)} />
      </svg>
    );
  }

  if (key === 'A' || key === 'B' || key === 'X' || key === 'Y' || key === 'FN') {
    const isConfirm = key === (swapAb ? 'A' : 'B');
    const bgColor = isConfirm ? rgbToRgba(theme.accent, 0.22) : fill;
    const borderColor = isConfirm ? rgbToRgba(theme.accent, 0.78) : stroke;
    const txtColor = isConfirm ? theme.accent : theme.text;
    return (
      <span
        aria-label={key}
        style={{
          width: size,
          height: size,
          backgroundColor: bgColor,
          border: `1.2px solid ${borderColor}`,
          color: txtColor,
          fontSize: Math.max(8, Math.round(size * 0.56)),
        }}
        className="inline-flex items-center justify-center rounded-full font-extrabold leading-none shrink-0 select-none"
      >
        {key}
      </span>
    );
  }

  const isShoulder = key === 'L1' || key === 'R1' || key === 'L2' || key === 'R2';
  const radius = isShoulder ? '4px 4px 6px 6px' : '999px';
  const label = key === 'SELECT' ? 'SEL' : key === 'START' ? 'STA' : key;
  return (
    <span
      aria-label={key}
      style={{
        height: Math.max(14, size - 1),
        minWidth: isShoulder ? Math.max(20, size + 4) : Math.max(24, size + 8),
        paddingLeft: 4,
        paddingRight: 4,
        borderRadius: radius,
        backgroundColor: fill,
        border: `1.2px solid ${stroke}`,
        color: theme.text,
        fontSize: Math.max(7.5, Math.round(size * 0.48)),
      }}
      className="inline-flex items-center justify-center font-extrabold tracking-tight leading-none shrink-0 select-none"
    >
      {label}
    </span>
  );
}

export function CommandHintStrip({
  hints,
  theme,
  swapAb = false,
  className = '',
}: {
  hints: ReadonlyArray<{ key: string; label: string }>;
  theme: KpTheme;
  swapAb?: boolean;
  className?: string;
}) {
  return (
    <div className={`flex flex-wrap items-center justify-center gap-x-3 gap-y-1 ${className}`}>
      {hints.map((h) => {
        const parts = h.key.split('/');
        return (
          <span key={`${h.key}-${h.label}`} className="inline-flex items-center gap-1 shrink-0">
            <span className="inline-flex items-center gap-0.5">
              {parts.map((p) => (
                <R36SButtonIcon key={p} btn={p} theme={theme} size={15} swapAb={swapAb} />
              ))}
            </span>
            <span style={{ color: theme.muted }} className="text-[10px] font-semibold leading-none">
              {h.label}
            </span>
          </span>
        );
      })}
    </div>
  );
}

export function FooterBar({
  theme,
  toast,
}: {
  theme: KpTheme;
  themeIndex?: number;
  hints?: Array<{ key: string; label: string }>;
  toast?: string | null;
}) {
  if (!toast) return null;

  return (
    <div
      style={{
        height: 32,
        borderRadius: 14,
        backgroundColor: theme.elevated,
        color: theme.accent,
        border: `1px solid ${rgbToRgba(theme.accent, 0.45)}`,
        boxShadow: `0 4px 18px ${rgbToRgba(theme.bg, 0.55)}`,
        bottom: 12,
      }}
      className="kp-toast-in absolute left-4 right-4 max-w-[520px] mx-auto z-30 flex items-center justify-center text-[12px] font-semibold px-4 pointer-events-none"
    >
      <span className="truncate">{toast}</span>
    </div>
  );
}
