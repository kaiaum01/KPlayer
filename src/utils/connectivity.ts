export type R36SPeerMode = 'off' | 'send' | 'receive';

export interface ConnectivitySettings {
  lyricOffsetMs: number;
  autoFetchCover: boolean;
  autoFetchLyrics: boolean;
  webRemoteEnabled: boolean;
  peerMode: R36SPeerMode;
  peerPin: string;
}

const STORAGE_KEY = 'kp_connectivity_v1';

function generatePeerPin(): string {
  return String(Math.floor(1000 + Math.random() * 9000));
}

export const DEFAULT_CONNECTIVITY: ConnectivitySettings = {
  lyricOffsetMs: 0,
  autoFetchCover: true,
  autoFetchLyrics: true,
  webRemoteEnabled: true,
  peerMode: 'off',
  peerPin: generatePeerPin(),
};

export function loadConnectivitySettings(): ConnectivitySettings {
  try {
    const raw = window.localStorage.getItem(STORAGE_KEY);
    if (!raw) return DEFAULT_CONNECTIVITY;
    const p = JSON.parse(raw) as Partial<ConnectivitySettings>;
    const off = typeof p.lyricOffsetMs === 'number'
      ? Math.max(-5000, Math.min(5000, Math.round(p.lyricOffsetMs / 500) * 500))
      : 0;
    const peerMode: R36SPeerMode =
      p.peerMode === 'send' || p.peerMode === 'receive' ? p.peerMode : 'off';
    const peerPin = typeof p.peerPin === 'string' && /^\d{4}$/.test(p.peerPin) ? p.peerPin : generatePeerPin();
    return {
      lyricOffsetMs: off,
      autoFetchCover: typeof p.autoFetchCover === 'boolean' ? p.autoFetchCover : true,
      autoFetchLyrics: typeof p.autoFetchLyrics === 'boolean' ? p.autoFetchLyrics : true,
      webRemoteEnabled: typeof p.webRemoteEnabled === 'boolean' ? p.webRemoteEnabled : true,
      peerMode,
      peerPin,
    };
  } catch {
    return DEFAULT_CONNECTIVITY;
  }
}

export function saveConnectivitySettings(settings: ConnectivitySettings): void {
  try {
    window.localStorage.setItem(STORAGE_KEY, JSON.stringify(settings));
  } catch {
    // Ignore quota errors
  }
}

export function formatLyricOffset(ms: number): string {
  if (ms === 0) return '0.0s';
  const sec = (ms / 1000).toFixed(1);
  return ms > 0 ? `+${sec}s` : `${sec}s`;
}

export function formatPeerMode(mode: R36SPeerMode, pin: string): string {
  if (mode === 'send') return `Enviando · PIN ${pin}`;
  if (mode === 'receive') return `Recebendo · PIN ${pin}`;
  return 'Desativado';
}
