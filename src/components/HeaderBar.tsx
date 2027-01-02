import React, { createContext, useContext, useEffect, useState } from 'react';
import { Battery, Clock3, Wifi, WifiOff } from 'lucide-react';
import type { KpTheme } from '../themes';
import { themeHairline } from './R36SIcons';
import playerIcon from '../../android/app/src/main/res/drawable/ic_kplayer_cover.png';

export interface UpdateBannerContextValue {
  currentVersion: string;
  updateAvailable: boolean;
  latestVersion: string;
  sleepRemainingMin?: number;
  onOpenUpdate?: () => void;
}

export const UpdateBannerContext = createContext<UpdateBannerContextValue>({
  currentVersion: '3.6.2',
  updateAvailable: false,
  latestVersion: '3.6.2',
  sleepRemainingMin: 0,
});

export function HeaderBar({
  theme,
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
  const NetworkIcon = online ? Wifi : WifiOff;
  const status = (
    <div className="flex items-center gap-3 shrink-0 font-semibold tabular-nums text-[12.5px]" style={{ color: theme.text }}>
      <span title={online ? 'Wi-Fi' : 'Offline'} aria-label={online ? 'Wi-Fi' : 'Offline'}>
        <NetworkIcon aria-hidden size={17} />
      </span>
      <span className="flex items-center gap-1" aria-label={battery == null ? 'Bateria' : `Bateria ${battery}%`}>
        <Battery aria-hidden size={19} />{battery == null ? '—' : `${battery}%`}
      </span>
      <span className="flex items-center gap-1">
        <Clock3 aria-hidden size={16} />{clock}
      </span>
    </div>
  );

  return (
    <div
      style={{
        backgroundColor: theme.panel,
        borderBottom: `1px solid ${themeHairline(theme)}`,
        height: 38,
      }}
      className="w-full flex items-center justify-between gap-2 px-3.5 relative shrink-0 z-10"
    >
      <div className="flex items-center gap-2 min-w-0">
        <img src={playerIcon} alt="" className="w-7 h-7 rounded shrink-0 object-contain" />
        <span
          style={{ color: theme.text }}
          className="text-[14px] font-extrabold tracking-tight truncate"
        >
          K PLAYER
        </span>
      </div>

      <div className="flex items-center justify-end gap-3 text-[12.5px] tabular-nums shrink-0">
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
