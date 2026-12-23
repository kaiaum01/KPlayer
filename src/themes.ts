export type KpUiStyle = 'blade';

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

export const DEFAULT_THEME_INDEX = 0;

export const KP_THEMES: KpTheme[] = [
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
];
