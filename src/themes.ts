export type KpUiStyle = 'original' | 'blade' | 'hifi' | 'editorial' | 'cinema';

export interface KpTheme {
  id: number;
  name: string;
  bg: string;
  panel: string;
  elevated: string;
  text: string;
  muted: string;
  accent: string;
  dim: string;
  isLight?: boolean;
  uiStyle?: KpUiStyle;
  accentFg?: string;
}

export const DEFAULT_THEME_INDEX = 14;
export const CLASSIC_COLOR_COUNT = DEFAULT_THEME_INDEX;
const THEME_GROUP_IDS = [14, 15, 16, 17, 0];

export function themeGroupName(index: number): string {
  if (index < CLASSIC_COLOR_COUNT) return 'Clássico';
  return index === DEFAULT_THEME_INDEX ? 'Console Blade • Tema Oficial' : KP_THEMES[index].name;
}

export function themeGroups(index: number): KpTheme[] {
  return THEME_GROUP_IDS.map((id) => KP_THEMES[id === 0 && index < CLASSIC_COLOR_COUNT ? index : id]);
}

export function stepThemeGroup(index: number, step: number): number {
  const group = THEME_GROUP_IDS.indexOf(index < CLASSIC_COLOR_COUNT ? 0 : index);
  return THEME_GROUP_IDS[(group + step + THEME_GROUP_IDS.length) % THEME_GROUP_IDS.length];
}

export function stepClassicColor(index: number, step: number): number {
  if (index >= CLASSIC_COLOR_COUNT) return 0;
  return (index + step + CLASSIC_COLOR_COUNT) % CLASSIC_COLOR_COUNT;
}

// Stable theme IDs shared with the native player and saved preferences.
export const KP_THEMES: KpTheme[] = [
  {
    id: 0,
    name: 'Preto e verde',
    bg: 'rgb(18, 18, 18)',
    panel: 'rgb(24, 24, 24)',
    elevated: 'rgb(36, 36, 36)',
    text: 'rgb(255, 255, 255)',
    muted: 'rgb(179, 179, 179)',
    accent: 'rgb(29, 185, 84)',
    dim: 'rgb(145, 145, 145)',
  },
  {
    id: 1,
    name: 'Preto e branco',
    bg: 'rgb(15, 15, 15)',
    panel: 'rgb(28, 28, 28)',
    elevated: 'rgb(45, 45, 45)',
    text: 'rgb(255, 255, 255)',
    muted: 'rgb(190, 190, 190)',
    accent: 'rgb(245, 245, 245)',
    dim: 'rgb(150, 150, 150)',
  },
  {
    id: 2,
    name: 'Branco e preto',
    bg: 'rgb(248, 248, 248)',
    panel: 'rgb(233, 233, 233)',
    elevated: 'rgb(218, 218, 218)',
    text: 'rgb(20, 20, 20)',
    muted: 'rgb(70, 70, 70)',
    accent: 'rgb(25, 25, 25)',
    dim: 'rgb(90, 90, 90)',
    isLight: true,
  },
  {
    id: 3,
    name: 'Verde e preto',
    bg: 'rgb(133, 218, 150)',
    panel: 'rgb(166, 231, 179)',
    elevated: 'rgb(190, 239, 199)',
    text: 'rgb(12, 35, 18)',
    muted: 'rgb(32, 78, 43)',
    accent: 'rgb(10, 45, 20)',
    dim: 'rgb(39, 91, 50)',
    isLight: true,
  },
  {
    id: 4,
    name: 'Preto e azul',
    bg: 'rgb(11, 17, 29)',
    panel: 'rgb(19, 29, 46)',
    elevated: 'rgb(31, 45, 68)',
    text: 'rgb(245, 249, 255)',
    muted: 'rgb(178, 193, 212)',
    accent: 'rgb(102, 182, 255)',
    dim: 'rgb(149, 165, 184)',
  },
  {
    id: 5,
    name: 'Preto e roxo',
    bg: 'rgb(22, 15, 30)',
    panel: 'rgb(35, 24, 45)',
    elevated: 'rgb(52, 38, 65)',
    text: 'rgb(252, 245, 255)',
    muted: 'rgb(204, 187, 215)',
    accent: 'rgb(211, 153, 255)',
    dim: 'rgb(170, 150, 184)',
  },
  {
    id: 6,
    name: 'Preto e vermelho',
    bg: 'rgb(24, 14, 15)',
    panel: 'rgb(39, 23, 24)',
    elevated: 'rgb(59, 35, 36)',
    text: 'rgb(255, 246, 246)',
    muted: 'rgb(218, 185, 185)',
    accent: 'rgb(255, 139, 139)',
    dim: 'rgb(185, 149, 149)',
  },
  {
    id: 7,
    name: 'Preto e dourado',
    bg: 'rgb(16, 14, 10)',
    panel: 'rgb(26, 22, 15)',
    elevated: 'rgb(40, 34, 22)',
    text: 'rgb(255, 250, 235)',
    muted: 'rgb(198, 186, 156)',
    accent: 'rgb(245, 183, 49)',
    dim: 'rgb(148, 136, 108)',
  },
  {
    id: 8,
    name: 'Preto e ciano',
    bg: 'rgb(9, 18, 22)',
    panel: 'rgb(15, 28, 35)',
    elevated: 'rgb(24, 43, 53)',
    text: 'rgb(240, 253, 255)',
    muted: 'rgb(162, 202, 212)',
    accent: 'rgb(34, 211, 238)',
    dim: 'rgb(116, 155, 166)',
  },
  {
    id: 9,
    name: 'Preto e laranja',
    bg: 'rgb(22, 14, 10)',
    panel: 'rgb(35, 22, 15)',
    elevated: 'rgb(52, 33, 22)',
    text: 'rgb(255, 248, 242)',
    muted: 'rgb(210, 182, 164)',
    accent: 'rgb(251, 146, 60)',
    dim: 'rgb(166, 134, 114)',
  },
  {
    id: 10,
    name: 'Preto e rosa',
    bg: 'rgb(24, 13, 22)',
    panel: 'rgb(38, 20, 34)',
    elevated: 'rgb(56, 30, 50)',
    text: 'rgb(255, 244, 252)',
    muted: 'rgb(214, 178, 205)',
    accent: 'rgb(244, 114, 182)',
    dim: 'rgb(170, 132, 160)',
  },
  {
    id: 11,
    name: 'Meia-noite Neon',
    bg: 'rgb(11, 11, 26)',
    panel: 'rgb(19, 19, 42)',
    elevated: 'rgb(31, 31, 66)',
    text: 'rgb(242, 248, 255)',
    muted: 'rgb(166, 178, 214)',
    accent: 'rgb(45, 212, 191)',
    dim: 'rgb(122, 134, 172)',
  },
  {
    id: 12,
    name: 'Retrô Game Boy',
    bg: 'rgb(155, 188, 15)',
    panel: 'rgb(139, 172, 15)',
    elevated: 'rgb(122, 156, 16)',
    text: 'rgb(15, 56, 15)',
    muted: 'rgb(40, 86, 36)',
    accent: 'rgb(15, 56, 15)',
    dim: 'rgb(48, 98, 48)',
    isLight: true,
  },
  {
    id: 13,
    name: 'Oceano Profundo',
    bg: 'rgb(7, 19, 32)',
    panel: 'rgb(12, 31, 52)',
    elevated: 'rgb(20, 46, 74)',
    text: 'rgb(240, 249, 255)',
    muted: 'rgb(158, 192, 220)',
    accent: 'rgb(56, 189, 248)',
    dim: 'rgb(114, 150, 180)',
  },
  {
    id: 14,
    name: 'Console Blade',
    bg: 'rgb(12, 14, 19)',
    panel: 'rgb(21, 25, 34)',
    elevated: 'rgb(28, 33, 45)',
    text: 'rgb(244, 246, 250)',
    muted: 'rgb(143, 153, 173)',
    accent: 'rgb(29, 185, 84)',
    dim: 'rgb(100, 110, 130)',
    uiStyle: 'blade',
    accentFg: 'rgb(5, 17, 9)',
  },
  // Secret themes unlocked via UP, UP, DOWN, DOWN, L1, R1.
  {
    id: 15,
    name: 'Hi-Fi Deck',
    bg: 'rgb(19, 18, 16)',
    panel: 'rgb(28, 26, 23)',
    elevated: 'rgb(37, 34, 30)',
    text: 'rgb(245, 239, 228)',
    muted: 'rgb(163, 154, 140)',
    accent: 'rgb(245, 158, 11)',
    dim: 'rgb(122, 113, 100)',
    uiStyle: 'hifi',
    accentFg: 'rgb(20, 13, 2)',
  },
  {
    id: 16,
    name: 'Editorial Claro',
    bg: 'rgb(243, 241, 235)',
    panel: 'rgb(255, 255, 255)',
    elevated: 'rgb(233, 229, 220)',
    text: 'rgb(18, 21, 28)',
    muted: 'rgb(91, 98, 112)',
    accent: 'rgb(37, 99, 235)',
    dim: 'rgb(120, 128, 142)',
    isLight: true,
    uiStyle: 'editorial',
    accentFg: 'rgb(255, 255, 255)',
  },
  {
    id: 17,
    name: 'Cinema Glass',
    bg: 'rgb(8, 8, 12)',
    panel: 'rgb(20, 20, 28)',
    elevated: 'rgb(32, 32, 44)',
    text: 'rgb(248, 247, 250)',
    muted: 'rgb(167, 163, 180)',
    accent: 'rgb(225, 29, 72)',
    dim: 'rgb(120, 116, 136)',
    uiStyle: 'cinema',
    accentFg: 'rgb(255, 255, 255)',
  },
];
