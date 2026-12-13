export interface YtTrack {
  id: string;
  title: string;
  artist: string;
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

export type YtTab = 'home' | 'search' | 'library';
export type YtSearchMode = 'music' | 'video';
export type YtMediaView = 'audio' | 'video';
export type YtRepeatMode = 'off' | 'all' | 'one';
