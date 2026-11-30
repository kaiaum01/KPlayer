import React, {
  forwardRef,
  useCallback,
  useEffect,
  useImperativeHandle,
  useMemo,
  useRef,
  useState,
} from 'react';
import {
  Lightbulb,
  Plug,
  Power,
  RefreshCw,
  SlidersHorizontal,
  Thermometer,
  Wifi,
  Plus,
  Trash2,
  X,
  Activity,
  Clock,
  Cpu,
  QrCode,
  LogOut,
  CheckCircle2,
} from 'lucide-react';
import type { KpTheme } from '../themes';
import type {
  LanguageCode,
  TuyaDevice,
  TuyaDeviceKind,
  TuyaDiscoveryResponse,
} from '../types';
import type { R36SButton } from './R36SControls';
import { tr } from '../i18n';
import { HeaderBar } from './HeaderBar';
import {
  FooterBar,
  ModernBackdrop,
  mixRgb,
  modernCardStyle,
  modernPanelStyle,
  rgbToRgba,
  themeHairline,
} from './R36SIcons';

export interface SmartHomeHandle {
  handleButton: (btn: R36SButton) => void;
}

interface SmartHomeScreenProps {
  theme: KpTheme;
  language: LanguageCode;
  locationLabel: string;
  toast: string | null;
  onNotify: (msg: string) => void;
  onBack: () => void;
}

const KIND_FILTERS: Array<{ key: 'all' | TuyaDeviceKind; label: string }> = [
  { key: 'all', label: 'Todos' },
  { key: 'light', label: 'Luzes' },
  { key: 'plug', label: 'Tomadas' },
  { key: 'climate', label: 'Clima' },
  { key: 'sensor', label: 'Sensores' },
];

const RGB_SWATCHES: Array<{ label: string; hex: string; hsv: string }> = [
  { label: 'Branco Quente', hex: '#fde68a', hsv: JSON.stringify({ h: 38, s: 320, v: 1000 }) },
  { label: 'Branco Frio', hex: '#e0f2fe', hsv: JSON.stringify({ h: 205, s: 120, v: 1000 }) },
  { label: 'Azul', hex: '#38bdf8', hsv: JSON.stringify({ h: 205, s: 900, v: 1000 }) },
  { label: 'Esmeralda', hex: '#34d399', hsv: JSON.stringify({ h: 155, s: 860, v: 950 }) },
  { label: 'Âmbar', hex: '#fb923c', hsv: JSON.stringify({ h: 28, s: 920, v: 1000 }) },
  { label: 'Coral', hex: '#f87171', hsv: JSON.stringify({ h: 4, s: 880, v: 960 }) },
];

const COUNTDOWN_OPTIONS = [
  { label: 'Off', seconds: 0 },
  { label: '15m', seconds: 900 },
  { label: '30m', seconds: 1800 },
  { label: '1h', seconds: 3600 },
  { label: '2h', seconds: 7200 },
];

const CATEGORY_OPTIONS = [
  { code: 'dj', label: 'Lâmpada / Fita LED' },
  { code: 'cz', label: 'Tomada / Interruptor' },
  { code: 'pc', label: 'Régua Smart' },
  { code: 'kt', label: 'Ar-Condicionado / Clima' },
  { code: 'fs', label: 'Ventilador Smart' },
  { code: 'wsdcg', label: 'Sensor Ambiente' },
];

function getDpValue<T extends boolean | number | string>(
  device: TuyaDevice,
  codes: string[],
  fallback: T
): T {
  for (const code of codes) {
    const hit = device.status.find((s) => s.code === code);
    if (hit && typeof hit.value === typeof fallback) {
      return hit.value as T;
    }
  }
  return fallback;
}

function DeviceKindIcon({
  kind,
  color,
  className = 'w-4 h-4',
}: {
  kind: TuyaDeviceKind;
  color: string;
  className?: string;
}) {
  if (kind === 'light') return <Lightbulb style={{ color }} className={className} />;
  if (kind === 'plug') return <Plug style={{ color }} className={className} />;
  if (kind === 'climate') return <Thermometer style={{ color }} className={className} />;
  if (kind === 'sensor') return <Activity style={{ color }} className={className} />;
  return <Cpu style={{ color }} className={className} />;
}

export const SmartHomeScreen = forwardRef<SmartHomeHandle, SmartHomeScreenProps>(
  function SmartHomeScreen({ theme, language, locationLabel, toast, onNotify, onBack }, ref) {
    const [devices, setDevices] = useState<TuyaDevice[]>([]);
    const [loading, setLoading] = useState(true);
    const [cloudConfigured, setCloudConfigured] = useState(false);
    const [qrLinked, setQrLinked] = useState(false);
    const [qrUserCode, setQrUserCode] = useState('');
    const [qrUsername, setQrUsername] = useState('');
    const [region, setRegion] = useState<'us' | 'eu' | 'cn' | 'in'>('us');
    const [cloudError, setCloudError] = useState<string | null>(null);
    const [lanDiscovered, setLanDiscovered] = useState(0);

    const [filterIdx, setFilterIdx] = useState(0);
    const [selectedIdx, setSelectedIdx] = useState(0);
    const [busyId, setBusyId] = useState<string | null>(null);

    const [qrOpen, setQrOpen] = useState(false);
    const [qrInputCode, setQrInputCode] = useState('');
    const [qrLoading, setQrLoading] = useState(false);
    const [qrError, setQrError] = useState<string | null>(null);
    const [qrDataUrl, setQrDataUrl] = useState<string | null>(null);
    const [qrToken, setQrToken] = useState<string | null>(null);
    const [qrActiveUserCode, setQrActiveUserCode] = useState('');
    const [qrExpiresAt, setQrExpiresAt] = useState<number>(0);
    const [qrSecondsLeft, setQrSecondsLeft] = useState<number>(0);
    const [qrStatusText, setQrStatusText] = useState('Aguardando leitura no app Smart Life...');

    const [addOpen, setAddOpen] = useState(false);
    const [formId, setFormId] = useState('');
    const [formName, setFormName] = useState('');
    const [formRoom, setFormRoom] = useState('Sala');
    const [formCategory, setFormCategory] = useState('dj');
    const [formIp, setFormIp] = useState('');
    const [formVersion, setFormVersion] = useState('3.3');
    const [formSaving, setFormSaving] = useState(false);

    const listRef = useRef<HTMLDivElement>(null);

    const discover = useCallback(async () => {
      setLoading(true);
      setCloudError(null);
      try {
        const res = await fetch('/api/tuya/discover');
        const data = (await res.json()) as TuyaDiscoveryResponse;
        if (data.ok) {
          setDevices(Array.isArray(data.devices) ? data.devices : []);
          setCloudConfigured(Boolean(data.cloudConfigured));
          setQrLinked(Boolean(data.qrLinked));
          setQrUserCode(data.qrUserCode || '');
          setQrUsername(data.qrUsername || '');
          setRegion(data.region || 'us');
          setLanDiscovered(Number(data.lanDiscovered || 0));
          setCloudError(data.cloudError || null);
        } else {
          setCloudError('Não foi possível consultar dispositivos Tuya.');
        }
      } catch {
        setCloudError('Falha de rede ao escanear dispositivos Tuya.');
      } finally {
        setLoading(false);
      }
    }, []);

    useEffect(() => {
      discover();
    }, [discover]);

    const resetQrState = useCallback(() => {
      setQrDataUrl(null);
      setQrToken(null);
      setQrActiveUserCode('');
      setQrExpiresAt(0);
      setQrSecondsLeft(0);
      setQrError(null);
      setQrStatusText('Aguardando leitura no app Smart Life...');
    }, []);

    const closeQrModal = useCallback(() => {
      setQrOpen(false);
      resetQrState();
    }, [resetQrState]);

    const requestQrCode = useCallback(
      async (codeOverride?: string) => {
        const code = (codeOverride ?? qrInputCode).trim();
        if (!/^[a-zA-Z0-9_-]{4,32}$/.test(code)) {
          setQrError('Digite um Código do Usuário válido (4 a 32 caracteres, sem espaços).');
          return;
        }
        setQrLoading(true);
        setQrError(null);
        try {
          const res = await fetch('/api/tuya/qr/start', {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify({ userCode: code }),
          });
          const data = (await res.json()) as {
            ok?: boolean;
            error?: string;
            qrToken?: string;
            qrDataUrl?: string;
            userCode?: string;
            expiresInSec?: number;
          };
          if (!res.ok || !data.ok || !data.qrToken || !data.qrDataUrl) {
            setQrError(data.error || 'Não foi possível gerar o QR Code no Smart Life.');
            return;
          }
          const ttl = Math.max(60, Number(data.expiresInSec || 180));
          setQrToken(data.qrToken);
          setQrDataUrl(data.qrDataUrl);
          setQrActiveUserCode(data.userCode || code);
          setQrExpiresAt(Date.now() + ttl * 1000);
          setQrSecondsLeft(ttl);
          setQrStatusText('Escaneie este QR Code no app Smart Life / Tuya Smart...');
        } catch {
          setQrError('Erro de conexão ao gerar QR Code com o servidor Tuya.');
        } finally {
          setQrLoading(false);
        }
      },
      [qrInputCode]
    );

    const handleQrLogout = useCallback(async () => {
      try {
        await fetch('/api/tuya/qr/logout', { method: 'POST' });
        setQrLinked(false);
        setQrUserCode('');
        setQrUsername('');
        onNotify('Conta Smart Life desconectada.');
        discover();
      } catch {
        onNotify('Não foi possível desconectar a conta Smart Life.');
      }
    }, [discover, onNotify]);

    // Countdown timer + 2.5s auto-poll while QR code is active
    useEffect(() => {
      if (!qrOpen || !qrToken || !qrActiveUserCode || !qrExpiresAt) return;
      let cancelled = false;
      let polling = false;

      const tickId = window.setInterval(() => {
        const left = Math.max(0, Math.ceil((qrExpiresAt - Date.now()) / 1000));
        setQrSecondsLeft(left);
        if (left === 0) {
          setQrStatusText('QR Code expirado. Gere um novo código para continuar.');
        }
      }, 1000);

      const pollOnce = async () => {
        if (cancelled || polling || Date.now() >= qrExpiresAt) return;
        polling = true;
        try {
          const url = `/api/tuya/qr/poll?token=${encodeURIComponent(qrToken)}&userCode=${encodeURIComponent(
            qrActiveUserCode
          )}`;
          const res = await fetch(url);
          const data = (await res.json()) as {
            ok?: boolean;
            confirmed?: boolean;
            message?: string;
            error?: string;
            userCode?: string;
            username?: string;
          };
          if (cancelled) return;
          if (data.ok && data.confirmed) {
            setQrOpen(false);
            resetQrState();
            onNotify(`Smart Life conectado (${data.userCode || qrActiveUserCode})!`);
            discover();
            return;
          }
          if (data.message) {
            setQrStatusText(data.message);
          } else if (data.error) {
            setQrError(data.error);
          }
        } catch {
          // Keep polling quietly on transient network hiccups
        } finally {
          polling = false;
        }
      };

      const pollId = window.setInterval(pollOnce, 2500);
      return () => {
        cancelled = true;
        window.clearInterval(tickId);
        window.clearInterval(pollId);
      };
    }, [qrOpen, qrToken, qrActiveUserCode, qrExpiresAt, discover, onNotify, resetQrState]);

    const filteredDevices = useMemo(() => {
      const f = KIND_FILTERS[filterIdx].key;
      if (f === 'all') return devices;
      return devices.filter((d) => d.kind === f);
    }, [devices, filterIdx]);

    useEffect(() => {
      if (selectedIdx >= filteredDevices.length && filteredDevices.length > 0) {
        setSelectedIdx(filteredDevices.length - 1);
      }
    }, [selectedIdx, filteredDevices.length]);

    useEffect(() => {
      const el = listRef.current?.querySelector<HTMLElement>(`[data-tuya-idx="${selectedIdx}"]`);
      el?.scrollIntoView({ block: 'nearest', behavior: 'smooth' });
    }, [selectedIdx]);

    const selectedDevice = filteredDevices[selectedIdx] ?? null;

    const sendCommand = useCallback(
      async (
        device: TuyaDevice,
        commands: Array<{ code: string; value: boolean | number | string }>,
        successMsg?: string
      ) => {
        setBusyId(device.id);
        try {
          const res = await fetch(`/api/tuya/devices/${encodeURIComponent(device.id)}/command`, {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify({ commands }),
          });
          const data = (await res.json()) as { ok?: boolean; error?: string; transport?: string };
          if (!res.ok || !data.ok) {
            onNotify(data.error || 'Não foi possível enviar comando ao dispositivo.');
            return;
          }
          // Update local optimistic state to match accepted command
          setDevices((prev) =>
            prev.map((d) => {
              if (d.id !== device.id) return d;
              const nextStatus = [...d.status];
              let nextPower = d.powerOn;
              for (const c of commands) {
                const idx = nextStatus.findIndex((s) => s.code === c.code);
                if (idx >= 0) nextStatus[idx] = { code: c.code, value: c.value };
                else nextStatus.push({ code: c.code, value: c.value });
                if (c.code === d.powerCode && typeof c.value === 'boolean') {
                  nextPower = c.value;
                }
              }
              return { ...d, powerOn: nextPower, status: nextStatus };
            })
          );
          if (successMsg) onNotify(successMsg);
        } catch {
          onNotify('Erro de conexão ao enviar comando.');
        } finally {
          setBusyId(null);
        }
      },
      [onNotify]
    );

    const togglePower = useCallback(
      (device: TuyaDevice) => {
        const nextVal = !device.powerOn;
        sendCommand(
          device,
          [{ code: device.powerCode || 'switch_1', value: nextVal }],
          `${device.name}: ${nextVal ? 'Ligado' : 'Desligado'}`
        );
      },
      [sendCommand]
    );

    const handleRegisterLocal = useCallback(
      async (e: React.FormEvent) => {
        e.preventDefault();
        if (!formId.trim()) {
          onNotify('Informe o Device ID do dispositivo Tuya.');
          return;
        }
        setFormSaving(true);
        try {
          const res = await fetch('/api/tuya/local/register', {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify({
              id: formId.trim(),
              name: formName.trim() || undefined,
              room: formRoom.trim() || 'Casa',
              category: formCategory,
              ip: formIp.trim() || undefined,
              version: formVersion,
            }),
          });
          const data = (await res.json()) as { ok?: boolean; error?: string };
          if (!res.ok || !data.ok) {
            onNotify(data.error || 'Erro ao salvar dispositivo.');
            return;
          }
          setAddOpen(false);
          setFormId('');
          setFormName('');
          setFormIp('');
          onNotify('Dispositivo Tuya salvo na lista local.');
          discover();
        } catch {
          onNotify('Erro de rede ao cadastrar dispositivo.');
        } finally {
          setFormSaving(false);
        }
      },
      [formId, formName, formRoom, formCategory, formIp, formVersion, onNotify, discover]
    );

    const handleRemoveLocal = useCallback(
      async (device: TuyaDevice) => {
        try {
          const res = await fetch(`/api/tuya/local/${encodeURIComponent(device.id)}`, {
            method: 'DELETE',
          });
          if (res.ok) {
            onNotify(`${device.name} removido da lista local.`);
            discover();
          }
        } catch {
          onNotify('Não foi possível remover o dispositivo.');
        }
      },
      [discover, onNotify]
    );

    useImperativeHandle(
      ref,
      () => ({
        handleButton: (btn: R36SButton) => {
          if (qrOpen) {
            if (btn === 'A') closeQrModal();
            return;
          }
          if (addOpen) {
            if (btn === 'A') setAddOpen(false);
            return;
          }
          if (btn === 'A') {
            onBack();
            return;
          }
          if (btn === 'Y') {
            discover();
            return;
          }
          if (btn === 'L2') {
            setQrOpen(true);
            return;
          }
          if (btn === 'LEFT' || btn === 'L1') {
            setFilterIdx((f) => (f + KIND_FILTERS.length - 1) % KIND_FILTERS.length);
            setSelectedIdx(0);
            return;
          }
          if (btn === 'RIGHT' || btn === 'R1') {
            setFilterIdx((f) => (f + 1) % KIND_FILTERS.length);
            setSelectedIdx(0);
            return;
          }
          if (btn === 'UP' && filteredDevices.length > 0) {
            setSelectedIdx((i) => (i + filteredDevices.length - 1) % filteredDevices.length);
            return;
          }
          if (btn === 'DOWN' && filteredDevices.length > 0) {
            setSelectedIdx((i) => (i + 1) % filteredDevices.length);
            return;
          }
          if (btn === 'B' && selectedDevice) {
            togglePower(selectedDevice);
            return;
          }
          if (btn === 'X') {
            setAddOpen(true);
          }
        },
      }),
      [qrOpen, closeQrModal, addOpen, onBack, discover, filteredDevices.length, selectedDevice, togglePower]
    );

    const activeBrightnessRaw = selectedDevice
      ? getDpValue(selectedDevice, ['bright_value_v2', 'bright_value'], 700)
      : 700;
    const activeBrightnessPct = Math.max(1, Math.min(100, Math.round(activeBrightnessRaw / 10)));
    const activeTempRaw = selectedDevice
      ? getDpValue(selectedDevice, ['temp_value_v2', 'temp_value'], 500)
      : 500;
    const activeWorkMode = selectedDevice
      ? getDpValue(selectedDevice, ['work_mode'], 'white')
      : 'white';
    const activeTargetTemp = selectedDevice
      ? getDpValue(selectedDevice, ['temp_set', 'target_temp'], 22)
      : 22;
    const activeCountdown = selectedDevice
      ? getDpValue(selectedDevice, ['countdown_1', 'countdown'], 0)
      : 0;
    const extraSwitches = useMemo(() => {
      if (!selectedDevice) return [];
      return selectedDevice.status.filter(
        (s) =>
          typeof s.value === 'boolean' &&
          s.code !== selectedDevice.powerCode &&
          s.code.toLowerCase().includes('switch')
      );
    }, [selectedDevice]);

    const sensorReadings = useMemo(() => {
      if (!selectedDevice) return [];
      return selectedDevice.status.filter(
        (s) =>
          !s.code.toLowerCase().includes('switch') &&
          !['bright_value_v2', 'bright_value', 'temp_value_v2', 'temp_value', 'work_mode', 'colour_data_v2', 'countdown_1', 'countdown'].includes(
            s.code
          )
      );
    }, [selectedDevice]);

    return (
      <div className="relative h-full w-full flex flex-col overflow-hidden">
        <ModernBackdrop theme={theme} />
        <HeaderBar theme={theme} section={tr('CASA SMART', language)} location={locationLabel} />

        <div className="relative z-10 flex-1 min-h-0 flex flex-col px-3.5 pt-2.5 pb-2 gap-2.5">
          {/* Top bar: Title + Filter Tabs + Scan / Add buttons */}
          <div className="flex flex-wrap items-center justify-between gap-2 shrink-0">
            <div className="min-w-0">
              <div className="flex items-center gap-2">
                <h2
                  style={{ color: theme.text }}
                  className="text-[19px] @min-[520px]:text-[21px] font-extrabold leading-none truncate"
                >
                  Casa Smart · Tuya IoT
                </h2>
              </div>
              <div
                style={{ color: theme.muted }}
                className="text-[11px] mt-1 flex items-center gap-1.5 flex-wrap tabular-nums"
              >
                {qrLinked ? (
                  <span style={{ color: theme.accent }} className="inline-flex items-center gap-1 font-bold">
                    <CheckCircle2 className="w-3 h-3" />
                    Smart Life ({qrUserCode || qrUsername || 'Conectado'})
                  </span>
                ) : (
                  <span>{cloudConfigured ? `Tuya Cloud (${region.toUpperCase()})` : 'Modo Rede Local (LAN)'}</span>
                )}
                <span aria-hidden="true">·</span>
                <span>{devices.length} {devices.length === 1 ? 'dispositivo' : 'dispositivos'}</span>
                {lanDiscovered > 0 && (
                  <>
                    <span aria-hidden="true">·</span>
                    <span>{lanDiscovered} via Wi-Fi LAN</span>
                  </>
                )}
              </div>
            </div>

            <div className="flex items-center gap-1.5 shrink-0 flex-wrap">
              {qrLinked ? (
                <button
                  type="button"
                  onClick={handleQrLogout}
                  style={{
                    backgroundColor: theme.elevated,
                    border: `1px solid ${themeHairline(theme)}`,
                    color: theme.muted,
                  }}
                  className="px-2.5 py-1.5 rounded-lg text-[11px] font-bold inline-flex items-center gap-1.5 cursor-pointer whitespace-nowrap shrink-0 hover:opacity-90"
                  title="Desconectar conta Smart Life"
                >
                  <LogOut className="w-3.5 h-3.5" />
                  Desconectar
                </button>
              ) : (
                <button
                  type="button"
                  onClick={() => setQrOpen(true)}
                  style={{
                    backgroundColor: theme.accent,
                    color: theme.bg,
                  }}
                  className="px-2.5 py-1.5 rounded-lg text-[11px] font-extrabold inline-flex items-center gap-1.5 cursor-pointer whitespace-nowrap shrink-0 hover:opacity-95"
                >
                  <QrCode className="w-3.5 h-3.5" />
                  QR Smart Life
                </button>
              )}
              <button
                type="button"
                onClick={() => setAddOpen(true)}
                style={{
                  backgroundColor: theme.elevated,
                  border: `1px solid ${themeHairline(theme)}`,
                  color: theme.text,
                }}
                className="px-2.5 py-1.5 rounded-lg text-[11px] font-bold inline-flex items-center gap-1.5 cursor-pointer whitespace-nowrap shrink-0 hover:opacity-90"
              >
                <Plus className="w-3.5 h-3.5" style={{ color: theme.accent }} />
                LAN
              </button>
              <button
                type="button"
                onClick={discover}
                disabled={loading}
                style={{
                  backgroundColor: rgbToRgba(theme.accent, 0.16),
                  border: `1px solid ${rgbToRgba(theme.accent, 0.4)}`,
                  color: theme.accent,
                }}
                className="px-2.5 py-1.5 rounded-lg text-[11px] font-bold inline-flex items-center gap-1.5 cursor-pointer whitespace-nowrap shrink-0 disabled:opacity-60"
              >
                <RefreshCw className={`w-3.5 h-3.5 ${loading ? 'animate-spin' : ''}`} />
                {loading ? 'Buscando...' : 'Escanear'}
              </button>
            </div>
          </div>

          {/* Segmented category tabs */}
          <div className="flex items-center gap-1.5 overflow-x-auto pb-0.5 shrink-0">
            {KIND_FILTERS.map((f, idx) => {
              const active = idx === filterIdx;
              return (
                <button
                  key={f.key}
                  type="button"
                  onClick={() => {
                    setFilterIdx(idx);
                    setSelectedIdx(0);
                  }}
                  style={{
                    backgroundColor: active ? theme.accent : theme.elevated,
                    color: active ? theme.bg : theme.muted,
                    border: `1px solid ${active ? theme.accent : themeHairline(theme)}`,
                  }}
                  className="px-3 py-1 rounded-lg text-[11px] font-bold whitespace-nowrap shrink-0 cursor-pointer transition-colors"
                >
                  {f.label}
                </button>
              );
            })}
          </div>

          {cloudError && (
            <div
              style={{
                backgroundColor: rgbToRgba('#f59e0b', 0.12),
                border: `1px solid ${rgbToRgba('#f59e0b', 0.35)}`,
                color: theme.text,
              }}
              className="px-3 py-1.5 rounded-lg text-[11px] shrink-0"
            >
              Aviso Tuya Cloud: {cloudError}
            </div>
          )}

          {/* Main Workspace: 2 columns on wider screens, stacked on compact */}
          {loading && devices.length === 0 ? (
            <div
              style={modernPanelStyle(theme, 14)}
              className="flex-1 min-h-0 flex flex-col items-center justify-center gap-2.5 p-6 text-center"
            >
              <Wifi style={{ color: theme.accent }} className="w-7 h-7 animate-pulse" />
              <div style={{ color: theme.text }} className="text-[14px] font-bold">
                Escaneando rede local (UDP 6666/6667) e Tuya Cloud...
              </div>
              <div style={{ color: theme.muted }} className="text-[11.5px] max-w-[380px]">
                Procurando lâmpadas, tomadas, interruptores, climatizadores e sensores compatíveis com Tuya Smart / Smart Life.
              </div>
            </div>
          ) : filteredDevices.length === 0 ? (
            <div
              style={modernPanelStyle(theme, 14)}
              className="flex-1 min-h-0 flex flex-col items-center justify-center gap-3 p-5 text-center overflow-y-auto"
            >
              <div
                style={{
                  backgroundColor: rgbToRgba(theme.accent, 0.14),
                  border: `1px solid ${rgbToRgba(theme.accent, 0.35)}`,
                }}
                className="w-12 h-12 rounded-2xl flex items-center justify-center"
              >
                <Wifi style={{ color: theme.accent }} className="w-6 h-6" />
              </div>
              <div style={{ color: theme.text }} className="text-[15px] font-extrabold">
                Nenhum dispositivo Tuya encontrado nesta rede
              </div>
              <p style={{ color: theme.muted }} className="text-[11.5px] leading-relaxed max-w-[440px]">
                {qrLinked
                  ? 'Sua conta Smart Life está conectada, mas nenhum dispositivo foi encontrado nesta categoria. Toque em Escanear para atualizar.'
                  : cloudConfigured
                    ? 'Sua conta Tuya Cloud está conectada, mas nenhum dispositivo foi retornado nesta categoria.'
                    : 'Conecte sua conta Smart Life / Tuya Smart escaneando um QR Code com o seu Código do Usuário (em Conta e Segurança no app Smart Life) para puxar e controlar todos os seus dispositivos automaticamente.'}
              </p>
              <div className="flex items-center gap-2 pt-1 flex-wrap justify-center">
                {!qrLinked && (
                  <button
                    type="button"
                    onClick={() => setQrOpen(true)}
                    style={{ backgroundColor: theme.accent, color: theme.bg }}
                    className="px-3.5 py-2 rounded-lg text-[11.5px] font-extrabold inline-flex items-center gap-1.5 cursor-pointer whitespace-nowrap"
                  >
                    <QrCode className="w-4 h-4" />
                    Conectar via QR Code
                  </button>
                )}
                <button
                  type="button"
                  onClick={discover}
                  style={{
                    backgroundColor: qrLinked ? theme.accent : theme.elevated,
                    border: `1px solid ${qrLinked ? theme.accent : themeHairline(theme)}`,
                    color: qrLinked ? theme.bg : theme.text,
                  }}
                  className="px-3.5 py-2 rounded-lg text-[11.5px] font-bold cursor-pointer whitespace-nowrap"
                >
                  Escanear novamente
                </button>
                <button
                  type="button"
                  onClick={() => setAddOpen(true)}
                  style={{
                    backgroundColor: theme.elevated,
                    border: `1px solid ${themeHairline(theme)}`,
                    color: theme.text,
                  }}
                  className="px-3.5 py-2 rounded-lg text-[11.5px] font-bold cursor-pointer whitespace-nowrap"
                >
                  Cadastrar por IP local
                </button>
              </div>
            </div>
          ) : (
            <div className="flex-1 min-h-0 grid grid-cols-1 @min-[540px]:grid-cols-12 gap-2.5 overflow-hidden">
              {/* Left Column: Device List */}
              <div
                ref={listRef}
                className="@min-[540px]:col-span-5 min-h-0 overflow-y-auto pr-0.5 space-y-1.5"
              >
                {filteredDevices.map((dev, idx) => {
                  const focused = idx === selectedIdx;
                  const busy = busyId === dev.id;
                  return (
                    <div
                      key={dev.id}
                      data-tuya-idx={idx}
                      onClick={() => setSelectedIdx(idx)}
                      style={modernCardStyle(theme, focused, 12)}
                      className="p-2.5 flex items-center justify-between gap-2.5 cursor-pointer transition-colors"
                    >
                      <div className="flex items-center gap-2.5 min-w-0 flex-1">
                        <div
                          style={{
                            backgroundColor: dev.powerOn
                              ? rgbToRgba(theme.accent, 0.2)
                              : rgbToRgba(theme.bg, 0.55),
                            border: `1px solid ${
                              dev.powerOn ? rgbToRgba(theme.accent, 0.45) : themeHairline(theme)
                            }`,
                          }}
                          className="w-9 h-9 rounded-xl flex items-center justify-center shrink-0"
                        >
                          <DeviceKindIcon
                            kind={dev.kind}
                            color={dev.powerOn ? theme.accent : theme.muted}
                          />
                        </div>
                        <div className="min-w-0 flex-1">
                          <div
                            style={{ color: theme.text }}
                            className="text-[13px] font-bold truncate leading-tight"
                          >
                            {dev.name}
                          </div>
                          <div
                            style={{ color: theme.muted }}
                            className="text-[10.5px] truncate mt-0.5 flex items-center gap-1 tabular-nums"
                          >
                            <span>{dev.room}</span>
                            <span aria-hidden="true">·</span>
                            <span>{dev.online ? (dev.powerOn ? 'Ligado' : 'Desligado') : 'Offline'}</span>
                            {dev.ip && (
                              <>
                                <span aria-hidden="true">·</span>
                                <span>{dev.ip}</span>
                              </>
                            )}
                          </div>
                        </div>
                      </div>

                      <button
                        type="button"
                        disabled={busy}
                        onClick={(e) => {
                          e.stopPropagation();
                          setSelectedIdx(idx);
                          togglePower(dev);
                        }}
                        aria-label={`Alternar energia de ${dev.name}`}
                        style={{
                          backgroundColor: dev.powerOn ? theme.accent : theme.elevated,
                          color: dev.powerOn ? theme.bg : theme.muted,
                          border: `1px solid ${dev.powerOn ? theme.accent : themeHairline(theme)}`,
                        }}
                        className="w-9 h-9 rounded-xl flex items-center justify-center shrink-0 cursor-pointer disabled:opacity-50"
                      >
                        <Power className="w-4 h-4" />
                      </button>
                    </div>
                  );
                })}
              </div>

              {/* Right Column: Selected Device Control & Configuration */}
              <div
                style={modernPanelStyle(theme, 14)}
                className="@min-[540px]:col-span-7 min-h-0 flex flex-col overflow-y-auto p-3.5 gap-3"
              >
                {selectedDevice ? (
                  <>
                    {/* Device Header */}
                    <div className="flex items-start justify-between gap-2 pb-2.5 border-b" style={{ borderColor: themeHairline(theme) }}>
                      <div className="min-w-0">
                        <div className="flex items-center gap-2">
                          <DeviceKindIcon
                            kind={selectedDevice.kind}
                            color={theme.accent}
                            className="w-4 h-4 shrink-0"
                          />
                          <h3
                            style={{ color: theme.text }}
                            className="text-[15px] font-extrabold truncate"
                          >
                            {selectedDevice.name}
                          </h3>
                        </div>
                        <div
                          style={{ color: theme.muted }}
                          className="text-[11px] mt-1 flex items-center gap-1.5 flex-wrap tabular-nums"
                        >
                          <span>{selectedDevice.room}</span>
                          <span aria-hidden="true">·</span>
                          <span>ID {selectedDevice.id.slice(0, 12)}</span>
                          {selectedDevice.ip && (
                            <>
                              <span aria-hidden="true">·</span>
                              <span>{selectedDevice.ip} (v{selectedDevice.version})</span>
                            </>
                          )}
                          <span aria-hidden="true">·</span>
                          <span>{selectedDevice.source.toUpperCase()}</span>
                        </div>
                      </div>

                      <div className="flex items-center gap-1.5 shrink-0">
                        {selectedDevice.source === 'local' && (
                          <button
                            type="button"
                            onClick={() => handleRemoveLocal(selectedDevice)}
                            style={{
                              backgroundColor: theme.elevated,
                              border: `1px solid ${themeHairline(theme)}`,
                              color: theme.muted,
                            }}
                            className="p-2 rounded-lg cursor-pointer hover:text-red-400"
                            title="Remover dispositivo local"
                          >
                            <Trash2 className="w-3.5 h-3.5" />
                          </button>
                        )}
                        <button
                          type="button"
                          disabled={busyId === selectedDevice.id}
                          onClick={() => togglePower(selectedDevice)}
                          style={{
                            backgroundColor: selectedDevice.powerOn ? theme.accent : theme.elevated,
                            color: selectedDevice.powerOn ? theme.bg : theme.text,
                            border: `1px solid ${
                              selectedDevice.powerOn ? theme.accent : themeHairline(theme)
                            }`,
                          }}
                          className="px-3 py-1.5 rounded-lg text-[11.5px] font-extrabold inline-flex items-center gap-1.5 cursor-pointer whitespace-nowrap"
                        >
                          <Power className="w-3.5 h-3.5" />
                          {selectedDevice.powerOn ? 'Ligado' : 'Desligado'}
                        </button>
                      </div>
                    </div>

                    {/* Light Controls */}
                    {selectedDevice.kind === 'light' && (
                      <div className="space-y-3">
                        <div>
                          <div className="flex items-center justify-between text-[11.5px] mb-1">
                            <span style={{ color: theme.text }} className="font-bold">
                              Brilho
                            </span>
                            <span style={{ color: theme.accent }} className="font-mono tabular-nums font-bold">
                              {activeBrightnessPct}%
                            </span>
                          </div>
                          <input
                            type="range"
                            min={10}
                            max={1000}
                            step={10}
                            value={activeBrightnessRaw}
                            onChange={(e) => {
                              const v = Number(e.target.value);
                              sendCommand(selectedDevice, [{ code: 'bright_value_v2', value: v }]);
                            }}
                            style={{ accentColor: theme.accent }}
                            className="w-full cursor-pointer"
                          />
                        </div>

                        <div>
                          <div className="flex items-center justify-between text-[11.5px] mb-1">
                            <span style={{ color: theme.text }} className="font-bold">
                              Temperatura de Cor (Quente ↔ Frio)
                            </span>
                            <span style={{ color: theme.muted }} className="font-mono tabular-nums">
                              {Math.round(activeTempRaw / 10)}%
                            </span>
                          </div>
                          <input
                            type="range"
                            min={0}
                            max={1000}
                            step={25}
                            value={activeTempRaw}
                            onChange={(e) => {
                              const v = Number(e.target.value);
                              sendCommand(selectedDevice, [{ code: 'temp_value_v2', value: v }]);
                            }}
                            style={{ accentColor: theme.accent }}
                            className="w-full cursor-pointer"
                          />
                        </div>

                        <div>
                          <div style={{ color: theme.text }} className="text-[11.5px] font-bold mb-1.5">
                            Modo e Cores Rápidas
                          </div>
                          <div className="flex items-center gap-1.5 flex-wrap mb-2">
                            {(
                              [
                                { id: 'white', label: 'Branco' },
                                { id: 'colour', label: 'Cor RGB' },
                                { id: 'scene', label: 'Cena' },
                                { id: 'music', label: 'Música' },
                              ] as const
                            ).map((m) => (
                              <button
                                key={m.id}
                                type="button"
                                onClick={() =>
                                  sendCommand(
                                    selectedDevice,
                                    [{ code: 'work_mode', value: m.id }],
                                    `Modo: ${m.label}`
                                  )
                                }
                                style={{
                                  backgroundColor:
                                    activeWorkMode === m.id ? theme.accent : theme.elevated,
                                  color: activeWorkMode === m.id ? theme.bg : theme.text,
                                  border: `1px solid ${themeHairline(theme)}`,
                                }}
                                className="px-2.5 py-1 rounded-lg text-[11px] font-bold cursor-pointer whitespace-nowrap"
                              >
                                {m.label}
                              </button>
                            ))}
                          </div>
                          <div className="flex items-center gap-2 flex-wrap">
                            {RGB_SWATCHES.map((sw) => (
                              <button
                                key={sw.label}
                                type="button"
                                title={sw.label}
                                onClick={() =>
                                  sendCommand(
                                    selectedDevice,
                                    [
                                      { code: 'work_mode', value: 'colour' },
                                      { code: 'colour_data_v2', value: sw.hsv },
                                    ],
                                    `Cor: ${sw.label}`
                                  )
                                }
                                style={{
                                  backgroundColor: sw.hex,
                                  border: `1px solid ${themeHairline(theme)}`,
                                }}
                                className="w-7 h-7 rounded-full cursor-pointer hover:scale-110 transition-transform"
                              />
                            ))}
                          </div>
                        </div>
                      </div>
                    )}

                    {/* Climate / AC Controls */}
                    {selectedDevice.kind === 'climate' && (
                      <div className="space-y-2.5">
                        <div className="flex items-center justify-between">
                          <span style={{ color: theme.text }} className="text-[12px] font-bold">
                            Temperatura Alvo
                          </span>
                          <div className="flex items-center gap-2">
                            <button
                              type="button"
                              onClick={() =>
                                sendCommand(selectedDevice, [
                                  { code: 'temp_set', value: Math.max(16, activeTargetTemp - 1) },
                                ])
                              }
                              style={{
                                backgroundColor: theme.elevated,
                                border: `1px solid ${themeHairline(theme)}`,
                                color: theme.text,
                              }}
                              className="w-8 h-8 rounded-lg font-extrabold cursor-pointer"
                            >
                              -
                            </button>
                            <span
                              style={{ color: theme.accent }}
                              className="text-[18px] font-extrabold font-mono tabular-nums w-14 text-center"
                            >
                              {activeTargetTemp}°C
                            </span>
                            <button
                              type="button"
                              onClick={() =>
                                sendCommand(selectedDevice, [
                                  { code: 'temp_set', value: Math.min(30, activeTargetTemp + 1) },
                                ])
                              }
                              style={{
                                backgroundColor: theme.elevated,
                                border: `1px solid ${themeHairline(theme)}`,
                                color: theme.text,
                              }}
                              className="w-8 h-8 rounded-lg font-extrabold cursor-pointer"
                            >
                              +
                            </button>
                          </div>
                        </div>
                        <div className="flex items-center gap-1.5 flex-wrap">
                          {(['low', 'mid', 'high', 'auto'] as const).map((spd) => (
                            <button
                              key={spd}
                              type="button"
                              onClick={() =>
                                sendCommand(
                                  selectedDevice,
                                  [{ code: 'fan_speed_enum', value: spd }],
                                  `Ventilação: ${spd}`
                                )
                              }
                              style={{
                                backgroundColor: theme.elevated,
                                border: `1px solid ${themeHairline(theme)}`,
                                color: theme.text,
                              }}
                              className="px-2.5 py-1 rounded-lg text-[11px] font-bold cursor-pointer uppercase"
                            >
                              {spd}
                            </button>
                          ))}
                        </div>
                      </div>
                    )}

                    {/* Multi-channel switches (Power Strips / Multi-gang) */}
                    {extraSwitches.length > 0 && (
                      <div>
                        <div style={{ color: theme.text }} className="text-[11.5px] font-bold mb-1.5">
                          Canais Individuais
                        </div>
                        <div className="grid grid-cols-2 gap-1.5">
                          {extraSwitches.map((sw) => (
                            <button
                              key={sw.code}
                              type="button"
                              onClick={() =>
                                sendCommand(selectedDevice, [
                                  { code: sw.code, value: !Boolean(sw.value) },
                                ])
                              }
                              style={{
                                backgroundColor: sw.value
                                  ? rgbToRgba(theme.accent, 0.2)
                                  : theme.elevated,
                                border: `1px solid ${
                                  sw.value ? rgbToRgba(theme.accent, 0.5) : themeHairline(theme)
                                }`,
                                color: theme.text,
                              }}
                              className="px-2.5 py-1.5 rounded-lg text-[11px] font-bold flex items-center justify-between cursor-pointer"
                            >
                              <span className="truncate">{sw.code}</span>
                              <span style={{ color: sw.value ? theme.accent : theme.muted }}>
                                {sw.value ? 'ON' : 'OFF'}
                              </span>
                            </button>
                          ))}
                        </div>
                      </div>
                    )}

                    {/* Countdown Timer (for lights, plugs, climate) */}
                    {selectedDevice.kind !== 'sensor' && (
                      <div>
                        <div
                          style={{ color: theme.text }}
                          className="text-[11.5px] font-bold mb-1.5 flex items-center gap-1.5"
                        >
                          <Clock className="w-3.5 h-3.5" style={{ color: theme.accent }} />
                          <span>Timer de Desligamento</span>
                          {activeCountdown > 0 && (
                            <span style={{ color: theme.accent }} className="font-mono tabular-nums">
                              · {Math.ceil(activeCountdown / 60)} min
                            </span>
                          )}
                        </div>
                        <div className="flex items-center gap-1.5 flex-wrap">
                          {COUNTDOWN_OPTIONS.map((opt) => (
                            <button
                              key={opt.label}
                              type="button"
                              onClick={() =>
                                sendCommand(
                                  selectedDevice,
                                  [{ code: 'countdown_1', value: opt.seconds }],
                                  opt.seconds > 0
                                    ? `Timer definido: ${opt.label}`
                                    : 'Timer desativado'
                                )
                              }
                              style={{
                                backgroundColor:
                                  activeCountdown === opt.seconds && opt.seconds > 0
                                    ? theme.accent
                                    : theme.elevated,
                                color:
                                  activeCountdown === opt.seconds && opt.seconds > 0
                                    ? theme.bg
                                    : theme.text,
                                border: `1px solid ${themeHairline(theme)}`,
                              }}
                              className="px-2.5 py-1 rounded-lg text-[11px] font-bold cursor-pointer whitespace-nowrap"
                            >
                              {opt.label}
                            </button>
                          ))}
                        </div>
                      </div>
                    )}

                    {/* Sensor / Extra DPs Table */}
                    {sensorReadings.length > 0 && (
                      <div className="pt-2 border-t" style={{ borderColor: themeHairline(theme) }}>
                        <div
                          style={{ color: theme.text }}
                          className="text-[11.5px] font-bold mb-1.5 flex items-center gap-1.5"
                        >
                          <SlidersHorizontal className="w-3.5 h-3.5" style={{ color: theme.accent }} />
                          Leituras e Parâmetros
                        </div>
                        <div className="grid grid-cols-2 gap-1.5">
                          {sensorReadings.slice(0, 8).map((s) => (
                            <div
                              key={s.code}
                              style={{
                                backgroundColor: mixRgb(theme.bg, theme.panel, 0.5),
                                border: `1px solid ${themeHairline(theme)}`,
                              }}
                              className="px-2.5 py-1.5 rounded-lg flex items-center justify-between gap-2 text-[11px]"
                            >
                              <span style={{ color: theme.muted }} className="truncate">
                                {s.code}
                              </span>
                              <span
                                style={{ color: theme.text }}
                                className="font-mono tabular-nums font-bold shrink-0"
                              >
                                {String(s.value)}
                              </span>
                            </div>
                          ))}
                        </div>
                      </div>
                    )}
                  </>
                ) : (
                  <div className="flex-1 flex items-center justify-center text-[12px]" style={{ color: theme.muted }}>
                    Selecione um dispositivo à esquerda para controlar e configurar.
                  </div>
                )}
              </div>
            </div>
          )}
        </div>

        {/* Local LAN Device Registration Modal (No Cloud API keys in UI) */}
        {addOpen && (
          <div className="absolute inset-0 z-40 bg-black/70 backdrop-blur-sm flex items-center justify-center p-4">
            <form
              onSubmit={handleRegisterLocal}
              style={modernPanelStyle(theme, 16)}
              className="w-full max-w-[420px] p-4 space-y-3"
            >
              <div className="flex items-center justify-between gap-2">
                <h3 style={{ color: theme.text }} className="text-[15px] font-extrabold">
                  Cadastrar Dispositivo Tuya (LAN)
                </h3>
                <button
                  type="button"
                  onClick={() => setAddOpen(false)}
                  style={{ color: theme.muted }}
                  className="p-1 rounded-lg cursor-pointer"
                  aria-label="Fechar"
                >
                  <X className="w-4 h-4" />
                </button>
              </div>
              <p style={{ color: theme.muted }} className="text-[11px] leading-snug">
                Informe o Device ID e o IP privado na sua rede Wi-Fi para organizar ou controlar o aparelho pela rede local.
              </p>

              <div className="grid grid-cols-1 gap-2">
                <label className="block">
                  <span style={{ color: theme.muted }} className="text-[10.5px] font-bold">
                    Device ID (Tuya / Smart Life)
                  </span>
                  <input
                    type="text"
                    required
                    value={formId}
                    onChange={(e) => setFormId(e.target.value)}
                    placeholder="ex: eb92a4c01234567890abcd"
                    style={{
                      backgroundColor: theme.bg,
                      border: `1px solid ${themeHairline(theme)}`,
                      color: theme.text,
                    }}
                    className="mt-0.5 w-full px-2.5 py-1.5 rounded-lg text-[12px] font-mono outline-none"
                  />
                </label>

                <div className="grid grid-cols-2 gap-2">
                  <label className="block">
                    <span style={{ color: theme.muted }} className="text-[10.5px] font-bold">
                      Nome
                    </span>
                    <input
                      type="text"
                      value={formName}
                      onChange={(e) => setFormName(e.target.value)}
                      placeholder="ex: Luz da Sala"
                      style={{
                        backgroundColor: theme.bg,
                        border: `1px solid ${themeHairline(theme)}`,
                        color: theme.text,
                      }}
                      className="mt-0.5 w-full px-2.5 py-1.5 rounded-lg text-[12px] outline-none"
                    />
                  </label>
                  <label className="block">
                    <span style={{ color: theme.muted }} className="text-[10.5px] font-bold">
                      Cômodo
                    </span>
                    <input
                      type="text"
                      value={formRoom}
                      onChange={(e) => setFormRoom(e.target.value)}
                      placeholder="ex: Quarto"
                      style={{
                        backgroundColor: theme.bg,
                        border: `1px solid ${themeHairline(theme)}`,
                        color: theme.text,
                      }}
                      className="mt-0.5 w-full px-2.5 py-1.5 rounded-lg text-[12px] outline-none"
                    />
                  </label>
                </div>

                <div className="grid grid-cols-2 gap-2">
                  <label className="block">
                    <span style={{ color: theme.muted }} className="text-[10.5px] font-bold">
                      Tipo
                    </span>
                    <select
                      value={formCategory}
                      onChange={(e) => setFormCategory(e.target.value)}
                      style={{
                        backgroundColor: theme.bg,
                        border: `1px solid ${themeHairline(theme)}`,
                        color: theme.text,
                      }}
                      className="mt-0.5 w-full px-2 py-1.5 rounded-lg text-[12px] outline-none"
                    >
                      {CATEGORY_OPTIONS.map((c) => (
                        <option key={c.code} value={c.code}>
                          {c.label}
                        </option>
                      ))}
                    </select>
                  </label>
                  <label className="block">
                    <span style={{ color: theme.muted }} className="text-[10.5px] font-bold">
                      IP na Rede Local (opcional)
                    </span>
                    <input
                      type="text"
                      value={formIp}
                      onChange={(e) => setFormIp(e.target.value)}
                      placeholder="192.168.0.50"
                      style={{
                        backgroundColor: theme.bg,
                        border: `1px solid ${themeHairline(theme)}`,
                        color: theme.text,
                      }}
                      className="mt-0.5 w-full px-2.5 py-1.5 rounded-lg text-[12px] font-mono outline-none"
                    />
                  </label>
                </div>

                <label className="block">
                  <span style={{ color: theme.muted }} className="text-[10.5px] font-bold">
                    Versão do Protocolo Tuya
                  </span>
                  <select
                    value={formVersion}
                    onChange={(e) => setFormVersion(e.target.value)}
                    style={{
                      backgroundColor: theme.bg,
                      border: `1px solid ${themeHairline(theme)}`,
                      color: theme.text,
                    }}
                    className="mt-0.5 w-full px-2 py-1.5 rounded-lg text-[12px] outline-none"
                  >
                    <option value="3.3">3.3 (Padrão)</option>
                    <option value="3.4">3.4</option>
                    <option value="3.5">3.5</option>
                    <option value="3.1">3.1 (Legado)</option>
                  </select>
                </label>
              </div>

              <div className="flex items-center justify-end gap-2 pt-1">
                <button
                  type="button"
                  onClick={() => setAddOpen(false)}
                  style={{
                    backgroundColor: theme.elevated,
                    border: `1px solid ${themeHairline(theme)}`,
                    color: theme.muted,
                  }}
                  className="px-3 py-1.5 rounded-lg text-[11.5px] font-bold cursor-pointer"
                >
                  Cancelar
                </button>
                <button
                  type="submit"
                  disabled={formSaving}
                  style={{ backgroundColor: theme.accent, color: theme.bg }}
                  className="px-3.5 py-1.5 rounded-lg text-[11.5px] font-extrabold cursor-pointer disabled:opacity-50"
                >
                  {formSaving ? 'Salvando...' : 'Salvar dispositivo'}
                </button>
              </div>
            </form>
          </div>
        )}

        {/* Smart Life / Tuya QR Code Login Modal */}
        {qrOpen && (
          <div className="absolute inset-0 z-50 bg-black/75 backdrop-blur-sm flex items-center justify-center p-3">
            <div
              style={modernPanelStyle(theme, 16)}
              className="w-full max-w-[420px] max-h-[94%] overflow-y-auto p-4 space-y-3"
            >
              <div className="flex items-center justify-between gap-2">
                <div className="flex items-center gap-2 min-w-0">
                  <QrCode className="w-4 h-4 shrink-0" style={{ color: theme.accent }} />
                  <h3 style={{ color: theme.text }} className="text-[15px] font-extrabold truncate">
                    Conectar Smart Life (QR Code)
                  </h3>
                </div>
                <button
                  type="button"
                  onClick={closeQrModal}
                  style={{ color: theme.muted }}
                  className="p-1 rounded-lg cursor-pointer"
                  aria-label="Fechar"
                >
                  <X className="w-4 h-4" />
                </button>
              </div>

              {!qrDataUrl ? (
                <form
                  onSubmit={(e) => {
                    e.preventDefault();
                    requestQrCode();
                  }}
                  className="space-y-3"
                >
                  <p style={{ color: theme.muted }} className="text-[11.5px] leading-relaxed">
                    No aplicativo <strong style={{ color: theme.text }}>Smart Life</strong> ou{' '}
                    <strong style={{ color: theme.text }}>Tuya Smart</strong>, abra{' '}
                    <strong style={{ color: theme.text }}>Eu → ⚙ → Conta e Segurança → Código do Usuário</strong> e
                    digite-o abaixo para gerar o QR Code oficial de login.
                  </p>

                  <label className="block">
                    <span style={{ color: theme.muted }} className="text-[11px] font-bold">
                      Código do Usuário (User Code)
                    </span>
                    <input
                      type="text"
                      required
                      autoFocus
                      value={qrInputCode}
                      onChange={(e) => {
                        setQrInputCode(e.target.value);
                        if (qrError) setQrError(null);
                      }}
                      placeholder="Digite o Código do Usuário do Smart Life"
                      style={{
                        backgroundColor: theme.bg,
                        border: `1px solid ${themeHairline(theme)}`,
                        color: theme.text,
                      }}
                      className="mt-1 w-full px-3 py-2 rounded-lg text-[13px] font-mono outline-none"
                    />
                  </label>

                  {qrError && (
                    <div
                      style={{
                        backgroundColor: rgbToRgba('#ef4444', 0.14),
                        border: `1px solid ${rgbToRgba('#ef4444', 0.4)}`,
                        color: theme.text,
                      }}
                      className="px-2.5 py-1.5 rounded-lg text-[11px]"
                    >
                      {qrError}
                    </div>
                  )}

                  <div className="flex items-center justify-end gap-2 pt-1">
                    <button
                      type="button"
                      onClick={closeQrModal}
                      style={{
                        backgroundColor: theme.elevated,
                        border: `1px solid ${themeHairline(theme)}`,
                        color: theme.muted,
                      }}
                      className="px-3 py-1.5 rounded-lg text-[11.5px] font-bold cursor-pointer"
                    >
                      Cancelar
                    </button>
                    <button
                      type="submit"
                      disabled={qrLoading}
                      style={{ backgroundColor: theme.accent, color: theme.bg }}
                      className="px-3.5 py-1.5 rounded-lg text-[11.5px] font-extrabold cursor-pointer disabled:opacity-50 inline-flex items-center gap-1.5"
                    >
                      <QrCode className="w-3.5 h-3.5" />
                      {qrLoading ? 'Gerando QR...' : 'Gerar QR Code'}
                    </button>
                  </div>
                </form>
              ) : (
                <div className="flex flex-col items-center text-center gap-2.5">
                  <div className="bg-white p-2.5 rounded-xl shadow-md">
                    <img
                      src={qrDataUrl}
                      alt="QR Code de login Smart Life"
                      className="w-[180px] h-[180px] block"
                    />
                  </div>

                  <div className="space-y-1">
                    <div style={{ color: theme.text }} className="text-[12px] font-bold">
                      Código: <span className="font-mono" style={{ color: theme.accent }}>{qrActiveUserCode}</span>
                      {' · '}
                      <span className="font-mono tabular-nums" style={{ color: qrSecondsLeft > 20 ? theme.muted : '#f59e0b' }}>
                        {qrSecondsLeft}s
                      </span>
                    </div>
                    <p style={{ color: theme.muted }} className="text-[11px] leading-snug max-w-[340px]">
                      Abra o <strong style={{ color: theme.text }}>Smart Life</strong>, toque em{' '}
                      <strong style={{ color: theme.text }}>+ → Escanear</strong> no canto superior e aponte a câmera
                      para confirmar o acesso.
                    </p>
                    <div style={{ color: theme.accent }} className="text-[11px] font-semibold">
                      {qrStatusText}
                    </div>
                  </div>

                  {qrError && (
                    <div
                      style={{
                        backgroundColor: rgbToRgba('#ef4444', 0.14),
                        border: `1px solid ${rgbToRgba('#ef4444', 0.4)}`,
                        color: theme.text,
                      }}
                      className="w-full px-2.5 py-1.5 rounded-lg text-[11px]"
                    >
                      {qrError}
                    </div>
                  )}

                  <div className="flex items-center justify-center gap-2 pt-1 flex-wrap">
                    <button
                      type="button"
                      onClick={() => requestQrCode(qrActiveUserCode)}
                      disabled={qrLoading}
                      style={{
                        backgroundColor: rgbToRgba(theme.accent, 0.16),
                        border: `1px solid ${rgbToRgba(theme.accent, 0.4)}`,
                        color: theme.accent,
                      }}
                      className="px-3 py-1.5 rounded-lg text-[11px] font-bold cursor-pointer disabled:opacity-50"
                    >
                      {qrLoading ? 'Gerando...' : 'Gerar novo QR'}
                    </button>
                    <button
                      type="button"
                      onClick={resetQrState}
                      style={{
                        backgroundColor: theme.elevated,
                        border: `1px solid ${themeHairline(theme)}`,
                        color: theme.text,
                      }}
                      className="px-3 py-1.5 rounded-lg text-[11px] font-bold cursor-pointer"
                    >
                      Trocar código
                    </button>
                  </div>
                </div>
              )}
            </div>
          </div>
        )}

        <FooterBar
          theme={theme}
          toast={toast}
          hints={[
            { key: 'B', label: 'Ligar/Desligar' },
            { key: 'L2', label: 'QR Smart Life' },
            { key: 'Y', label: 'Escanear' },
            { key: 'X', label: 'LAN' },
            { key: 'A', label: 'Voltar' },
          ]}
        />
      </div>
    );
  }
);
