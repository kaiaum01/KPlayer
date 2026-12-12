import React, { createContext, useContext, useEffect, useState } from 'react';
import { Battery, Clock3, Wifi, WifiOff } from 'lucide-react';
import type { KpTheme } from '../themes';
import { rgbToRgba, themeHairline } from './R36SIcons';
import playerIcon from '../../android/app/src/main/res/drawable/ic_kplayer_cover.png';

export interface UpdateBannerContextValue {
  currentVersion: string;
  updateAvailable: boolean;
  latestVersion: string;
  sleepRemainingMin?: number;
  onOpenUpdate?: () => void;
}

export const UpdateBannerContext = createContext<UpdateBannerContextValue>({
  currentVersion: '2.2.1',
  updateAvailable: false,
  latestVersion: '2.2.1',
  sleepRemainingMin: 0,
});

export function HeaderBar({
  theme,
  section,
  location,
}: {
  theme: KpTheme;
  section: string;
  location: string;
}) {
  const updateCtx = useContext(UpdateBannerContext);
  const [clock, setClock] = useState(() => {
    const d = new Date();
    return `${String(d.getHours()).padStart(2, '0')}:${String(d.getMinutes()).padStart(2, '0')}`;
  });
  const [battery, setBattery] = useState<number | null>(null);
  const [online, setOnline] = useState(() => navigator.onLine);

  useEffect(() => {
    const id = setInterval(() => {
      const d = new Date();
      setClock(
        `${String(d.getHours()).padStart(2, '0')}:${String(d.getMinutes()).padStart(2, '0')}`
      );
    }, 10_000);

    const nav = navigator as Navigator & {
      getBattery?: () => Promise<EventTarget & { level: number }>;
    };
    let active = true;
    let batteryMonitor: (EventTarget & { level: number }) | undefined;
    const updateBattery = () => {
      if (batteryMonitor) setBattery(Math.round(batteryMonitor.level * 100));
    };
    const updateNetwork = () => setOnline(navigator.onLine);
    nav.getBattery?.().then((monitor) => {
      if (!active) return;
      batteryMonitor = monitor;
      updateBattery();
      monitor.addEventListener('levelchange', updateBattery);
    }).catch(() => {});
    window.addEventListener('online', updateNetwork);
    window.addEventListener('offline', updateNetwork);
    return () => {
      active = false;
      clearInterval(id);
      batteryMonitor?.removeEventListener('levelchange', updateBattery);
      window.removeEventListener('online', updateNetwork);
      window.removeEventListener('offline', updateNetwork);
    };
  }, []);

  const sleepMin = updateCtx.sleepRemainingMin ?? 0;
  const uiStyle = theme.uiStyle ?? 'original';
  const NetworkIcon = online ? Wifi : WifiOff;
  const status = (
    <div className="flex items-center gap-2.5 shrink-0 font-semibold tabular-nums text-[11px]" style={{ color: theme.text }}>
      <span title={online ? 'Wi-Fi' : 'Offline'} aria-label={online ? 'Wi-Fi' : 'Offline'}>
        <NetworkIcon aria-hidden size={14} />
      </span>
      <span className="flex items-center gap-1" aria-label={battery == null ? 'Bateria' : `Bateria ${battery}%`}>
        <Battery aria-hidden size={16} />{battery == null ? '—' : `${battery}%`}
      </span>
      <span className="flex items-center gap-1">
        <Clock3 aria-hidden size={13} />{clock}
      </span>
    </div>
  );

  if (uiStyle !== 'original') {
    const isCinema = uiStyle === 'cinema';
    return (
      <div
        style={{
          backgroundColor: isCinema ? rgbToRgba(theme.panel, 0.72) : theme.panel,
          borderBottom: `1px solid ${themeHairline(theme)}`,
          height: 38,
          ...(isCinema ? { backdropFilter: 'blur(14px)' } : {}),
        }}
        className="w-full flex items-center justify-between gap-2 px-3.5 relative shrink-0 z-10"
      >
        <div className="flex items-center gap-2 min-w-0">
          <img src={playerIcon} alt="" className="w-6 h-6 rounded shrink-0 object-contain" />
          <span
            style={{ color: theme.text }}
            className="text-[12.5px] font-bold tracking-tight truncate"
          >
            K PLAYER
          </span>
          <span style={{ color: theme.muted }} className="text-[12px] shrink-0">
            ·
          </span>
          <span
            style={{ color: theme.muted }}
            className="text-[12px] font-medium truncate"
          >
            {section}
          </span>
        </div>

        <div className="flex items-center justify-end gap-3 text-[11px] tabular-nums shrink-0">
          {sleepMin > 0 && (
            <span style={{ color: theme.accent }} className="font-bold whitespace-nowrap">
              ZZZ {sleepMin}m
            </span>
          )}
          {updateCtx.updateAvailable && (
            <button
              type="button"
              onClick={() => updateCtx.onOpenUpdate?.()}
              style={{
                backgroundColor: theme.accent,
                color: theme.accentFg ?? theme.bg,
                borderRadius: 4,
              }}
              className="h-[20px] px-1.5 flex items-center text-[10px] font-bold shrink-0 cursor-pointer"
              title={`Nova versão v${updateCtx.latestVersion} disponível`}
            >
              v{updateCtx.latestVersion}
            </button>
          )}
          {status}
        </div>
      </div>
    );
  }

  return (
    <div
      style={{
        backgroundColor: rgbToRgba(theme.panel, 0.85),
        borderBottom: `1px solid ${themeHairline(theme)}`,
        height: 34,
      }}
      className="w-full flex items-center justify-between gap-2 px-3 sm:px-4 relative shrink-0 z-10"
    >
      <div className="flex items-center gap-1.5 sm:gap-2 min-w-0 flex-1">
        <img src={playerIcon} alt="" className="w-5 h-5 rounded shrink-0 object-contain" />
        <span
          style={{ color: theme.text }}
          className="text-[13px] sm:text-[14px] font-bold tracking-wide shrink-0"
        >
          K PLAYER
        </span>
        <span style={{ color: theme.dim }} className="text-[10.5px] shrink-0 hidden @min-[420px]:inline">
          {updateCtx.currentVersion}
        </span>
        <span
          style={{ color: theme.muted }}
          className="text-[11px] ml-0.5 truncate max-w-[140px] hidden @min-[620px]:inline"
        >
          {location}
        </span>
      </div>

      <div
        style={{ backgroundColor: theme.elevated, color: theme.muted }}
        className="max-w-[34%] @min-[520px]:w-[144px] h-[20px] rounded-full flex items-center justify-center text-[10px] sm:text-[10.5px] font-semibold tracking-wider shrink-0 px-2.5"
      >
        <span className="truncate">{section}</span>
      </div>

      <div className="flex items-center justify-end gap-2 sm:gap-2.5 text-[11.5px] sm:text-[12px] flex-1 min-w-0">
        {sleepMin > 0 && (
          <span
            style={{ color: theme.accent }}
            className="text-[10.5px] font-bold tabular-nums shrink-0 whitespace-nowrap"
            title={`Timer de sono ativo: ${sleepMin} min restantes`}
          >
            ZZZ {sleepMin}m
          </span>
        )}
        {updateCtx.updateAvailable && (
          <button
            type="button"
            onClick={() => updateCtx.onOpenUpdate?.()}
            style={{
              backgroundColor: rgbToRgba(theme.accent, 0.18),
              border: `1px solid ${rgbToRgba(theme.accent, 0.55)}`,
              color: theme.accent,
            }}
            className="h-[22px] px-2 rounded-full flex items-center gap-1 text-[9.5px] sm:text-[10px] font-extrabold shrink-0 cursor-pointer transition-all hover:brightness-110"
            title={`Nova versão v${updateCtx.latestVersion} disponível — pressione SELECT para atualizar`}
          >
            <span className="whitespace-nowrap">
              v{updateCtx.latestVersion}
            </span>
            <span className="hidden @min-[520px]:inline opacity-80">· SELECT</span>
          </button>
        )}
        {status}
      </div>
    </div>
  );
}
