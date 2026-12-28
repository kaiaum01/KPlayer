import React, { forwardRef, useCallback, useEffect, useImperativeHandle, useState } from 'react';
import {
  ArrowLeft,
  Bluetooth,
  Headphones,
  RefreshCw,
  Sliders,
  Volume2,
} from 'lucide-react';
import type { KpTheme } from '../themes';
import type { LanguageCode } from '../types';
import { tr } from '../i18n';
import { HeaderBar } from './HeaderBar';
import type { R36SButton } from './R36SControls';
import { themeHairline, rgbToRgba } from './R36SIcons';

export interface BluetoothScreenHandle {
  handleButton: (btn: R36SButton) => void;
}

interface BluetoothScreenProps {
  theme: KpTheme;
  language: LanguageCode;
  locationLabel: string;
  onBack: () => void;
  onOpenOptions: () => void;
  onNotify: (msg: string) => void;
}

interface AudioOutputInfo {
  deviceId: string;
  label: string;
}

interface WebBluetoothNavigator extends Navigator {
  bluetooth?: {
    requestDevice: (options: { acceptAllDevices: boolean }) => Promise<{ id: string; name?: string }>;
  };
}

interface ExtendedMediaDevices extends MediaDevices {
  selectAudioOutput?: () => Promise<MediaDeviceInfo>;
}

export const BluetoothScreen = forwardRef<BluetoothScreenHandle, BluetoothScreenProps>(
  function BluetoothScreen({ theme, language, locationLabel, onBack, onOpenOptions, onNotify }, ref) {
    const [outputs, setOutputs] = useState<AudioOutputInfo[]>([]);
    const [loadingOutputs, setLoadingOutputs] = useState(false);
    const [pairing, setPairing] = useState(false);
    const [lastDevice, setLastDevice] = useState<{ id: string; name: string } | null>(null);
    const [statusMsg, setStatusMsg] = useState<string | null>(null);

    const hasWebBluetooth = typeof navigator !== 'undefined' && Boolean((navigator as WebBluetoothNavigator).bluetooth);
    const hasSelectOutput =
      typeof navigator !== 'undefined' &&
      Boolean((navigator.mediaDevices as ExtendedMediaDevices | undefined)?.selectAudioOutput);
    const hasEnumerate =
      typeof navigator !== 'undefined' && Boolean(navigator.mediaDevices?.enumerateDevices);

    const refreshOutputs = useCallback(async () => {
      if (!hasEnumerate) {
        setOutputs([]);
        return;
      }
      setLoadingOutputs(true);
      try {
        const list = await navigator.mediaDevices.enumerateDevices();
        const audioOuts = list
          .filter((d) => d.kind === 'audiooutput')
          .map((d, idx) => ({
            deviceId: d.deviceId || `out-${idx}`,
            label: d.label || `Saída de áudio ${idx + 1}`,
          }));
        setOutputs(audioOuts);
      } catch {
        setOutputs([]);
        setStatusMsg('Não foi possível listar as saídas de áudio deste navegador.');
      } finally {
        setLoadingOutputs(false);
      }
    }, [hasEnumerate]);

    useEffect(() => {
      void refreshOutputs();
    }, [refreshOutputs]);

    const handleSelectAudioOutput = useCallback(async () => {
      const md = navigator.mediaDevices as ExtendedMediaDevices | undefined;
      if (!md?.selectAudioOutput) {
        setStatusMsg('Seu navegador não permite escolher a saída de áudio pela página. Use as configurações de som do sistema.');
        onNotify('Seleção direta de saída não suportada neste navegador');
        return;
      }
      try {
        const chosen = await md.selectAudioOutput();
        const name = chosen.label || 'Saída de áudio selecionada';
        setStatusMsg(`Saída selecionada: ${name}`);
        onNotify(`Saída ativa: ${name}`);
        void refreshOutputs();
      } catch (err) {
        if ((err as DOMException)?.name === 'NotAllowedError') {
          setStatusMsg('Seleção cancelada pelo usuário.');
        } else {
          setStatusMsg('Não foi possível abrir o seletor de saída de áudio.');
        }
      }
    }, [onNotify, refreshOutputs]);

    const handleScanBluetooth = useCallback(async () => {
      const nav = navigator as WebBluetoothNavigator;
      if (!nav.bluetooth) {
        setStatusMsg(
          'Web Bluetooth não está disponível neste navegador. No R36S nativo, o KPlayer busca e pareia fones diretamente via bluetoothctl.',
        );
        onNotify('Web Bluetooth indisponível neste navegador');
        return;
      }
      setPairing(true);
      setStatusMsg('Aguardando escolha de dispositivo Bluetooth...');
      try {
        const device = await nav.bluetooth.requestDevice({ acceptAllDevices: true });
        const info = { id: device.id, name: device.name || 'Dispositivo sem nome' };
        setLastDevice(info);
        setStatusMsg(`Dispositivo selecionado: ${info.name}`);
        onNotify(`Bluetooth: ${info.name}`);
      } catch (err) {
        if ((err as DOMException)?.name === 'NotFoundError') {
          setStatusMsg('Busca cancelada.');
        } else {
          setStatusMsg('Falha ao buscar dispositivos Bluetooth neste navegador.');
        }
      } finally {
        setPairing(false);
      }
    }, [onNotify]);

    useImperativeHandle(ref, () => ({
      handleButton: (btn: R36SButton) => {
        if (btn === 'A') {
          onBack();
        } else if (btn === 'X') {
          void handleScanBluetooth();
        } else if (btn === 'Y') {
          void refreshOutputs();
        } else if (btn === 'B') {
          void handleSelectAudioOutput();
        }
      },
    }));

    const accentFg = theme.accentFg ?? theme.bg;

    return (
      <div className="flex flex-col h-full min-h-0" style={{ backgroundColor: theme.bg, color: theme.text }}>
        <HeaderBar theme={theme} section="Bluetooth" location={locationLabel} />

        <div className="flex-1 min-h-0 overflow-y-auto kp-scroll p-3 space-y-3">
          {/* Action Toolbar */}
          <div
            className="p-3 rounded-xl flex flex-wrap items-center gap-2"
            style={{
              backgroundColor: theme.panel,
              border: `1px solid ${themeHairline(theme)}`,
            }}
          >
            <div className="flex items-center gap-2.5 mr-auto min-w-[200px]">
              <div
                className="w-10 h-10 rounded-xl grid place-items-center shrink-0"
                style={{ backgroundColor: rgbToRgba(theme.accent, 0.16), color: theme.accent }}
              >
                <Bluetooth size={20} />
              </div>
              <div className="min-w-0">
                <div className="text-sm font-extrabold leading-tight">
                  {tr('Parear saída Bluetooth', language)}
                </div>
                <div className="text-[11px] truncate" style={{ color: theme.muted }}>
                  {hasWebBluetooth
                    ? 'Web Bluetooth disponível neste navegador'
                    : 'Modo navegador · saída gerenciada pelo sistema'}
                </div>
              </div>
            </div>

            <button
              type="button"
              onClick={() => void handleScanBluetooth()}
              disabled={pairing}
              className="h-9 px-3 rounded-lg text-xs font-extrabold flex items-center gap-1.5 cursor-pointer disabled:opacity-60"
              style={{ backgroundColor: theme.accent, color: accentFg }}
            >
              <Bluetooth size={14} />
              {pairing ? 'Buscando...' : 'Buscar Bluetooth (X)'}
            </button>

            <button
              type="button"
              onClick={() => void handleSelectAudioOutput()}
              className="h-9 px-3 rounded-lg text-xs font-bold flex items-center gap-1.5 cursor-pointer"
              style={{
                backgroundColor: theme.elevated,
                color: theme.text,
                border: `1px solid ${hasSelectOutput ? theme.accent : themeHairline(theme)}`,
              }}
            >
              <Headphones size={14} style={{ color: hasSelectOutput ? theme.accent : theme.muted }} />
              Escolher saída (B)
            </button>

            <button
              type="button"
              onClick={() => void refreshOutputs()}
              disabled={loadingOutputs}
              className="h-9 px-3 rounded-lg text-xs font-bold flex items-center gap-1.5 cursor-pointer disabled:opacity-60"
              style={{
                backgroundColor: theme.elevated,
                color: theme.text,
                border: `1px solid ${themeHairline(theme)}`,
              }}
            >
              <RefreshCw size={13} className={loadingOutputs ? 'animate-spin' : ''} />
              Atualizar (Y)
            </button>
          </div>

          {statusMsg && (
            <div
              className="px-3 py-2.5 rounded-xl text-xs font-semibold"
              style={{
                backgroundColor: rgbToRgba(theme.accent, 0.12),
                border: `1px solid ${rgbToRgba(theme.accent, 0.35)}`,
                color: theme.text,
              }}
            >
              {statusMsg}
            </div>
          )}

          {lastDevice && (
            <div
              className="p-3 rounded-xl flex items-center gap-3"
              style={{
                backgroundColor: theme.panel,
                border: `1px solid ${theme.accent}`,
              }}
            >
              <Bluetooth size={18} style={{ color: theme.accent }} />
              <div className="min-w-0 flex-1">
                <div className="text-sm font-bold truncate">{lastDevice.name}</div>
                <div className="text-[11px] font-mono truncate" style={{ color: theme.muted }}>
                  ID: {lastDevice.id}
                </div>
              </div>
            </div>
          )}

          {/* Real Detected Audio Outputs */}
          <div
            className="p-3 rounded-xl space-y-2"
            style={{
              backgroundColor: theme.panel,
              border: `1px solid ${themeHairline(theme)}`,
            }}
          >
            <div className="flex items-center justify-between gap-2">
              <div className="flex items-center gap-2 text-xs font-extrabold uppercase tracking-wider" style={{ color: theme.muted }}>
                <Volume2 size={14} style={{ color: theme.accent }} />
                Saídas de áudio detectadas ({outputs.length})
              </div>
            </div>

            {outputs.length === 0 ? (
              <div className="py-5 text-center space-y-2">
                <div className="text-xs" style={{ color: theme.muted }}>
                  Nenhuma saída de áudio listada pelo navegador ainda.
                </div>
                <button
                  type="button"
                  onClick={() => void refreshOutputs()}
                  className="px-3 py-1.5 rounded-lg text-xs font-bold cursor-pointer"
                  style={{
                    backgroundColor: theme.elevated,
                    color: theme.text,
                    border: `1px solid ${themeHairline(theme)}`,
                  }}
                >
                  Verificar novamente
                </button>
              </div>
            ) : (
              <div className="space-y-1.5">
                {outputs.map((out) => (
                  <div
                    key={out.deviceId}
                    className="px-3 py-2 rounded-lg flex items-center justify-between gap-2"
                    style={{
                      backgroundColor: theme.elevated,
                      border: `1px solid ${themeHairline(theme)}`,
                    }}
                  >
                    <div className="flex items-center gap-2 min-w-0">
                      <Headphones size={15} style={{ color: theme.accent }} className="shrink-0" />
                      <span className="text-xs font-semibold truncate">{out.label}</span>
                    </div>
                    <span className="text-[10px] font-mono shrink-0" style={{ color: theme.muted }}>
                      {out.deviceId === 'default' ? 'Padrão' : 'Disponível'}
                    </span>
                  </div>
                ))}
              </div>
            )}
          </div>

          {/* R36S Native Guidance + Quick Navigation */}
          <div
            className="p-3 rounded-xl space-y-2.5"
            style={{
              backgroundColor: theme.panel,
              border: `1px solid ${themeHairline(theme)}`,
            }}
          >
            <div className="text-xs font-extrabold">No console R36S (nativo)</div>
            <p className="text-[11.5px] leading-relaxed" style={{ color: theme.muted }}>
              Coloque o fone ou caixa em modo de pareamento e abra o bloco Bluetooth no menu principal (ou Opções → Bluetooth). O KPlayer executa busca e conexão diretamente via <span className="font-mono">bluetoothctl</span> e define a saída de áudio automaticamente.
            </p>
            <div className="flex flex-wrap items-center gap-2 pt-0.5">
              <button
                type="button"
                onClick={onOpenOptions}
                className="h-8 px-3 rounded-lg text-xs font-bold flex items-center gap-1.5 cursor-pointer"
                style={{
                  backgroundColor: theme.elevated,
                  color: theme.text,
                  border: `1px solid ${themeHairline(theme)}`,
                }}
              >
                <Sliders size={13} style={{ color: theme.accent }} />
                Abrir Opções de Áudio
              </button>
              <button
                type="button"
                onClick={onBack}
                className="h-8 px-3 rounded-lg text-xs font-bold flex items-center gap-1.5 cursor-pointer"
                style={{
                  backgroundColor: theme.elevated,
                  color: theme.text,
                  border: `1px solid ${themeHairline(theme)}`,
                }}
              >
                <ArrowLeft size={13} />
                Voltar ao Início (A)
              </button>
            </div>
          </div>
        </div>
      </div>
    );
  },
);
