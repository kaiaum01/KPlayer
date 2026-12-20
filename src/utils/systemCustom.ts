export type RemappableActionId =
  | 'default'
  | 'duck'
  | 'hold'
  | 'lyrics'
  | 'eq'
  | 'sleep'
  | 'fav'
  | 'mute';

export type MiniPlayerComboId = 'L3+R3' | 'L1+R1' | 'FN+START';

export interface ButtonRemapConfig {
  X: RemappableActionId;
  Y: RemappableActionId;
  L2: RemappableActionId;
  R2: RemappableActionId;
  miniCombo: MiniPlayerComboId;
}

export interface SystemCustomSettings {
  buttonRemap: ButtonRemapConfig;
  hiddenHomeTiles: number[];
}

export const REMAPPABLE_ACTION_ORDER: ReadonlyArray<RemappableActionId> = [
  'default',
  'duck',
  'hold',
  'lyrics',
  'eq',
  'sleep',
  'fav',
  'mute',
];

export const REMAPPABLE_ACTION_LABELS: Record<RemappableActionId, string> = {
  default: 'Padrão da tela',
  duck: 'Mixer Jogo + Música',
  hold: 'Modo Bolso (Hold)',
  lyrics: 'Mostrar / ocultar letras',
  eq: 'Trocar Equalizador',
  sleep: 'Timer de sono rápido',
  fav: 'Favoritar faixa',
  mute: 'Mudo rápido',
};

export const MINI_COMBO_ORDER: ReadonlyArray<MiniPlayerComboId> = [
  'L3+R3',
  'L1+R1',
  'FN+START',
];

export const HOME_SHORTCUT_SLOTS: ReadonlyArray<{ id: number; label: string }> = [
  { id: 0, label: 'Músicas & Biblioteca' },
  { id: 1, label: 'Vídeos' },
  { id: 2, label: 'Rádio Online' },
  { id: 3, label: 'YouTube' },
  { id: 4, label: 'TV / IPTV' },
  { id: 5, label: 'Podcasts' },
  { id: 6, label: 'Notícias' },
  { id: 7, label: 'Placar da Bola' },
  { id: 8, label: 'Clima' },
  { id: 9, label: 'Casa Inteligente' },
  { id: 10, label: 'Gerenciador' },
  { id: 11, label: 'K IA' },
];

const STORAGE_KEY = 'kp_system_custom_v1';

export const DEFAULT_SYSTEM_CUSTOM: SystemCustomSettings = {
  buttonRemap: {
    X: 'default',
    Y: 'default',
    L2: 'default',
    R2: 'default',
    miniCombo: 'L3+R3',
  },
  hiddenHomeTiles: [],
};

function sanitizeAction(v: unknown): RemappableActionId {
  return REMAPPABLE_ACTION_ORDER.includes(v as RemappableActionId)
    ? (v as RemappableActionId)
    : 'default';
}

export function loadSystemCustomSettings(): SystemCustomSettings {
  try {
    const raw = window.localStorage.getItem(STORAGE_KEY);
    if (!raw) return DEFAULT_SYSTEM_CUSTOM;
    const p = JSON.parse(raw) as Partial<SystemCustomSettings>;
    const br = p.buttonRemap ?? ({} as Partial<ButtonRemapConfig>);
    const combo: MiniPlayerComboId = MINI_COMBO_ORDER.includes(br.miniCombo as MiniPlayerComboId)
      ? (br.miniCombo as MiniPlayerComboId)
      : 'L3+R3';
    const hidden = Array.isArray(p.hiddenHomeTiles)
      ? p.hiddenHomeTiles.filter((n): n is number => typeof n === 'number' && Number.isInteger(n) && n >= 0 && n < 16)
      : [];
    return {
      buttonRemap: {
        X: sanitizeAction(br.X),
        Y: sanitizeAction(br.Y),
        L2: sanitizeAction(br.L2),
        R2: sanitizeAction(br.R2),
        miniCombo: combo,
      },
      hiddenHomeTiles: Array.from(new Set(hidden)),
    };
  } catch {
    return DEFAULT_SYSTEM_CUSTOM;
  }
}

export function saveSystemCustomSettings(settings: SystemCustomSettings): void {
  try {
    window.localStorage.setItem(STORAGE_KEY, JSON.stringify(settings));
  } catch {
    // Ignore quota errors
  }
}
