export type BatteryProfileId = 'performance' | 'balanced' | 'eco';
export type HoldUnlockCombo = 'L2+R2' | 'FN+SELECT';

export interface GamePlaylistRule {
  id: string;
  label: string;
  keyword: string;
  moodQuery: string;
  targetMixPct: number;
  enabled: boolean;
}

export interface GamerModeSettings {
  batteryProfile: BatteryProfileId;
  autoEcoBelow20: boolean;
  holdCombo: HoldUnlockCombo;
  holdDimToMin: boolean;
  gameMixPct: number;
  gamePlaylistRules: GamePlaylistRule[];
}

const STORAGE_KEY = 'kp_gamer_mode_v1';

export const DEFAULT_GAME_PLAYLIST_RULES: GamePlaylistRule[] = [
  {
    id: 'rpg',
    label: 'RPG / Aventura',
    keyword: 'rpg,zelda,pokemon,final fantasy,chrono',
    moodQuery: 'lo-fi chill',
    targetMixPct: 45,
    enabled: true,
  },
  {
    id: 'racing',
    label: 'Corrida',
    keyword: 'racing,mario kart,gran turismo,burnout,out run',
    moodQuery: 'electronic synthwave',
    targetMixPct: 60,
    enabled: true,
  },
  {
    id: 'action',
    label: 'Ação / Beat em up',
    keyword: 'action,metal slug,contra,streets of rage,doom',
    moodQuery: 'rock',
    targetMixPct: 50,
    enabled: true,
  },
  {
    id: 'fighting',
    label: 'Luta / Arcade',
    keyword: 'kof,street fighter,tekken,mortal kombat,capcom',
    moodQuery: 'hip-hop',
    targetMixPct: 55,
    enabled: true,
  },
];

export const DEFAULT_GAMER_MODE: GamerModeSettings = {
  batteryProfile: 'balanced',
  autoEcoBelow20: true,
  holdCombo: 'L2+R2',
  holdDimToMin: true,
  gameMixPct: 55,
  gamePlaylistRules: DEFAULT_GAME_PLAYLIST_RULES,
};

export const BATTERY_PROFILE_LABELS: Record<BatteryProfileId, string> = {
  performance: 'Desempenho',
  balanced: 'Equilibrado',
  eco: 'Economia',
};

export const BATTERY_PROFILE_ORDER: ReadonlyArray<BatteryProfileId> = [
  'performance',
  'balanced',
  'eco',
];

export function loadGamerModeSettings(): GamerModeSettings {
  try {
    const raw = window.localStorage.getItem(STORAGE_KEY);
    if (!raw) return DEFAULT_GAMER_MODE;
    const p = JSON.parse(raw) as Partial<GamerModeSettings>;
    const profile: BatteryProfileId =
      p.batteryProfile === 'performance' || p.batteryProfile === 'balanced' || p.batteryProfile === 'eco'
        ? p.batteryProfile
        : 'balanced';
    const combo: HoldUnlockCombo = p.holdCombo === 'FN+SELECT' ? 'FN+SELECT' : 'L2+R2';
    const mix = typeof p.gameMixPct === 'number' ? Math.max(10, Math.min(100, Math.round(p.gameMixPct))) : 55;
    const rules =
      Array.isArray(p.gamePlaylistRules) && p.gamePlaylistRules.length > 0
        ? p.gamePlaylistRules
        : DEFAULT_GAME_PLAYLIST_RULES;
    return {
      batteryProfile: profile,
      autoEcoBelow20: typeof p.autoEcoBelow20 === 'boolean' ? p.autoEcoBelow20 : true,
      holdCombo: combo,
      holdDimToMin: typeof p.holdDimToMin === 'boolean' ? p.holdDimToMin : true,
      gameMixPct: mix,
      gamePlaylistRules: rules,
    };
  } catch {
    return DEFAULT_GAMER_MODE;
  }
}

export function saveGamerModeSettings(settings: GamerModeSettings): void {
  try {
    window.localStorage.setItem(STORAGE_KEY, JSON.stringify(settings));
  } catch {
    // Ignore quota errors
  }
}

export function getBatteryProfileBrightnessCap(profile: BatteryProfileId): number {
  if (profile === 'eco') return 45;
  if (profile === 'balanced') return 85;
  return 100;
}

export function getBatteryProfileSummary(profile: BatteryProfileId): string {
  if (profile === 'eco') return 'Brilho ≤45% · menos animações';
  if (profile === 'balanced') return 'Brilho ≤85% · uso diário';
  return 'Brilho 100% · máximo visual';
}

export function matchGamePlaylistRule(
  gameTitle: string,
  rules: GamePlaylistRule[]
): GamePlaylistRule | null {
  const hay = gameTitle.toLowerCase();
  for (const rule of rules) {
    if (!rule.enabled) continue;
    const keys = rule.keyword
      .split(',')
      .map((k) => k.trim().toLowerCase())
      .filter(Boolean);
    if (keys.some((k) => hay.includes(k))) return rule;
  }
  return null;
}
