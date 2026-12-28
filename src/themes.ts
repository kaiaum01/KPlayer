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
    bg: 'rgb(0, 0, 0)',
    panel: 'rgb(5, 6, 9)',
    elevated: 'rgb(13, 15, 20)',
    text: 'rgb(255, 255, 255)',
    muted: 'rgb(198, 205, 218)',
    accent: 'rgb(29, 215, 96)',
    dim: 'rgb(142, 150, 166)',
    uiStyle: 'blade',
    accentFg: 'rgb(0, 0, 0)',
  },
];
