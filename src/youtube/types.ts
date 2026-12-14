export interface YtTrack {
  id: string;
  title: string;
  artist: string;
  channelId?: string;
  thumbnail: string;
  duration?: string;
  isLive?: boolean;
  publishedAt?: string;
}

export interface YtPlaylist {
  id: string;
  title: string;
  description: string;
  thumbnail: string;
  itemCount: number;
  owner?: string;
}

export interface YtChannel {
  id: string;
  title: string;
  description: string;
  thumbnail: string;
}

export interface YtAuthUser {
  name: string;
  avatarUrl: string;
  channelTitle?: string;
}

export interface YtAuthStatus {
  configured: boolean;
  searchConfigured: boolean;
  connected: boolean;
  user: YtAuthUser | null;
}

export interface YtQrFlow {
  flowId: string;
  userCode: string;
  verificationUrl: string;
  qrDataUrl: string;
  expiresIn: number;
  interval: number;
}

export interface YtSkipSegment {
  startMs: number;
  endMs: number;
  category: string;
}

export interface YtSubChannel {
  id: string;
  name: string;
  addedAt: number;
}

export interface YtResumeEntry {
  posMs: number;
  durMs: number;
  updatedAt: number;
}

export interface YtPreferences {
  quality: 'auto' | '360' | '480';
  sponsorblock: boolean;
  sbCategories: string;
  autoplay: boolean;
  hideShorts: boolean;
  hideSeen: boolean;
  resumeEnabled: boolean;
  region: string;
}

export type YtTab = 'home' | 'search' | 'library' | 'prefs';
export type YtLibrarySection = 'recent' | 'favorites' | 'subs' | 'account' | 'blocked';
export type YtSearchMode = 'music' | 'video';
export type YtMediaView = 'audio' | 'video';
export type YtRepeatMode = 'off' | 'all' | 'one';
