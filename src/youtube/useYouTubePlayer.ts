import { useCallback, useEffect, useRef, useState } from 'react';

interface YtPlayerInstance {
  loadVideoById: (videoId: string) => void;
  playVideo: () => void;
  pauseVideo: () => void;
  seekTo: (seconds: number, allowSeekAhead: boolean) => void;
  getCurrentTime: () => number;
  getDuration: () => number;
  getPlayerState: () => number;
  setVolume: (volume: number) => void;
  getVolume: () => number;
  getIframe?: () => HTMLIFrameElement;
  destroy: () => void;
}

interface YtNamespace {
  Player: new (
    element: HTMLElement | string,
    options: {
      videoId?: string;
      host?: string;
      width?: string | number;
      height?: string | number;
      playerVars?: Record<string, string | number>;
      events?: {
        onReady?: (event: { target: YtPlayerInstance }) => void;
        onStateChange?: (event: { data: number }) => void;
        onError?: (event: { data: number }) => void;
      };
    }
  ) => YtPlayerInstance;
  PlayerState?: {
    ENDED: number;
    PLAYING: number;
    PAUSED: number;
    BUFFERING: number;
    CUED: number;
  };
}

declare global {
  interface Window {
    YT?: YtNamespace;
    onYouTubeIframeAPIReady?: () => void;
  }
}

let ytApiPromise: Promise<YtNamespace> | null = null;

function loadYouTubeIframeApi(): Promise<YtNamespace> {
  if (window.YT?.Player) return Promise.resolve(window.YT);
  if (ytApiPromise) return ytApiPromise;

  ytApiPromise = new Promise<YtNamespace>((resolve, reject) => {
    const existing = document.querySelector('script[src="https://www.youtube.com/iframe_api"]');

    const prevReady = window.onYouTubeIframeAPIReady;
    window.onYouTubeIframeAPIReady = () => {
      if (prevReady) prevReady();
      if (window.YT?.Player) resolve(window.YT);
      else {
        ytApiPromise = null;
        reject(new Error('yt_api_missing'));
      }
    };

    if (!existing) {
      const script = document.createElement('script');
      script.src = 'https://www.youtube.com/iframe_api';
      script.async = true;
      script.onerror = () => {
        ytApiPromise = null;
        reject(new Error('yt_api_error'));
      };
      document.head.appendChild(script);
    }
  });

  return ytApiPromise;
}

export function preloadYouTubeIframeApi(): void {
  if (typeof window === 'undefined' || window.YT?.Player || ytApiPromise) return;
  void loadYouTubeIframeApi().catch(() => {
    // Retry lazily when the user starts playback.
  });
}

function hardenYouTubeIframe(player: YtPlayerInstance | null | undefined, title?: string): void {
  try {
    const iframe = player?.getIframe?.();
    if (!iframe) return;
    iframe.setAttribute('allow', 'autoplay; encrypted-media; picture-in-picture; fullscreen');
    iframe.setAttribute('referrerpolicy', 'strict-origin-when-cross-origin');
    iframe.setAttribute('title', title || 'YouTube Music');
    iframe.style.width = '100%';
    iframe.style.height = '100%';
    iframe.style.border = '0';
    iframe.style.display = 'block';
  } catch {
    // Ignore cross-origin frame errors
  }
}

function isTopLevelWindow(): boolean {
  try {
    return typeof window !== 'undefined' && window.self === window.top;
  } catch {
    return false;
  }
}

export interface UseYouTubePlayerOptions {
  videoId: string | null;
  volume: number;
  onEnded: () => void;
  onError?: (code: number) => void;
}

export function useYouTubePlayer({ videoId, volume, onEnded, onError }: UseYouTubePlayerOptions) {
  const containerRef = useRef<HTMLDivElement | null>(null);
  const playerRef = useRef<YtPlayerInstance | null>(null);
  const readyRef = useRef(false);
  const activeVideoRef = useRef<string | null>(null);
  const onEndedRef = useRef(onEnded);
  const onErrorRef = useRef(onError);
  const volumeRef = useRef(volume);
  const nocookieTriedRef = useRef<string | null>(null);
  const autoplayCheckRef = useRef<number | null>(null);
  const currentStateRef = useRef<number>(-1);

  onEndedRef.current = onEnded;
  onErrorRef.current = onError;
  volumeRef.current = volume;

  const [isPlaying, setIsPlaying] = useState(false);
  const [isBuffering, setIsBuffering] = useState(false);
  const [needsUserPlay, setNeedsUserPlay] = useState(false);
  const [currentSec, setCurrentSec] = useState(0);
  const [durationSec, setDurationSec] = useState(0);
  const [playerError, setPlayerError] = useState<string | null>(null);
  const [errorCode, setErrorCode] = useState<number | null>(null);
  const [embedHost, setEmbedHost] = useState<'https://www.youtube.com' | 'https://www.youtube-nocookie.com'>('https://www.youtube.com');
  const [reloadTick, setReloadTick] = useState(0);

  const clearAutoplayCheck = useCallback(() => {
    if (autoplayCheckRef.current !== null) {
      window.clearTimeout(autoplayCheckRef.current);
      autoplayCheckRef.current = null;
    }
  }, []);

  const scheduleAutoplayCheck = useCallback(() => {
    clearAutoplayCheck();
    autoplayCheckRef.current = window.setTimeout(() => {
      autoplayCheckRef.current = null;
      const st = currentStateRef.current;
      // State 1 = playing, 3 = buffering. If still unstarted (-1), paused (2) or cued (5),
      // the browser blocked unmuted autoplay inside the iframe so ask the user to click Play.
      if (st !== 1 && st !== 3) {
        setIsBuffering(false);
        setNeedsUserPlay(true);
      }
    }, 2200);
  }, [clearAutoplayCheck]);

  useEffect(() => {
    if (!videoId) {
      clearAutoplayCheck();
      readyRef.current = false;
      activeVideoRef.current = null;
      nocookieTriedRef.current = null;
      currentStateRef.current = -1;
      try {
        playerRef.current?.destroy();
      } catch {
        // Ignore cleanup errors
      }
      playerRef.current = null;
      if (containerRef.current) containerRef.current.replaceChildren();
      setIsPlaying(false);
      setIsBuffering(false);
      setNeedsUserPlay(false);
      setCurrentSec(0);
      setDurationSec(0);
      setPlayerError(null);
      setErrorCode(null);
      setEmbedHost('https://www.youtube.com');
      return;
    }
    if (!containerRef.current) return;
    let cancelled = false;
    setPlayerError(null);
    setErrorCode(null);
    setNeedsUserPlay(false);
    currentStateRef.current = -1;

    if (playerRef.current && readyRef.current && reloadTick === 0) {
      if (activeVideoRef.current !== videoId) {
        activeVideoRef.current = videoId;
        nocookieTriedRef.current = null;
        setIsPlaying(false);
        setCurrentSec(0);
        setDurationSec(0);
        setIsBuffering(true);
        try {
          playerRef.current.loadVideoById(videoId);
          playerRef.current.playVideo();
          scheduleAutoplayCheck();
        } catch {
          setIsBuffering(false);
          setPlayerError('Não foi possível carregar este vídeo.');
        }
      }
      return;
    }

    // Rebuilding player (first load, retry, or fallback to youtube-nocookie.com)
    readyRef.current = false;
    try {
      playerRef.current?.destroy();
    } catch {
      // Ignore cleanup errors
    }
    playerRef.current = null;

    void loadYouTubeIframeApi()
      .then((YT) => {
        if (cancelled || !containerRef.current) return;
        const hostEl = containerRef.current;
        hostEl.replaceChildren();
        const mount = document.createElement('div');
        mount.style.width = '100%';
        mount.style.height = '100%';
        hostEl.appendChild(mount);

        activeVideoRef.current = videoId;
        setIsBuffering(true);
        setIsPlaying(false);
        setCurrentSec(0);
        setDurationSec(0);

        const playerVars: Record<string, string | number> = {
          autoplay: 1,
          playsinline: 1,
          rel: 0,
          modestbranding: 1,
          controls: 1,
          enablejsapi: 1,
        };
        // Avoid Error 152/153 when origin doesn't match the referrer inside nested preview iframes.
        if (isTopLevelWindow() && window.location?.origin?.startsWith('http')) {
          playerVars.origin = window.location.origin;
        }

        const instance = new YT.Player(mount, {
          videoId,
          host: embedHost,
          width: '100%',
          height: '100%',
          playerVars,
          events: {
            onReady: (ev) => {
              if (cancelled) return;
              readyRef.current = true;
              hardenYouTubeIframe(ev.target);
              try {
                ev.target.setVolume(Math.max(0, Math.min(100, volumeRef.current)));
                ev.target.playVideo();
              } catch {
                // Autoplay may wait for user interaction
              }
              scheduleAutoplayCheck();
            },
            onStateChange: (ev) => {
              if (cancelled) return;
              const state = ev.data;
              currentStateRef.current = state;
              if (state === 1) {
                clearAutoplayCheck();
                setIsPlaying(true);
                setIsBuffering(false);
                setNeedsUserPlay(false);
                setPlayerError(null);
                setErrorCode(null);
              } else if (state === 2) {
                clearAutoplayCheck();
                setIsPlaying(false);
                setIsBuffering(false);
              } else if (state === 3) {
                clearAutoplayCheck();
                setIsBuffering(true);
                setNeedsUserPlay(false);
              } else if (state === 5) {
                // Cued: video loaded, waiting for user play gesture
                clearAutoplayCheck();
                setIsPlaying(false);
                setIsBuffering(false);
                setNeedsUserPlay(true);
              } else if (state === 0) {
                clearAutoplayCheck();
                setIsPlaying(false);
                setIsBuffering(false);
                setNeedsUserPlay(false);
                onEndedRef.current();
              }
            },
            onError: (ev) => {
              if (cancelled) return;
              clearAutoplayCheck();
              // Retry once with youtube-nocookie.com on embed configuration / restriction errors
              if (
                (ev.data === 150 || ev.data === 152 || ev.data === 153) &&
                embedHost === 'https://www.youtube.com' &&
                nocookieTriedRef.current !== videoId
              ) {
                nocookieTriedRef.current = videoId;
                setEmbedHost('https://www.youtube-nocookie.com');
                setReloadTick((t) => t + 1);
                return;
              }
              setIsPlaying(false);
              setIsBuffering(false);
              setNeedsUserPlay(false);
              setErrorCode(ev.data);
              const msg =
                ev.data === 101 || ev.data === 150
                  ? 'Este vídeo não permite reprodução incorporada.'
                  : ev.data === 152 || ev.data === 153
                  ? 'Erro de configuração do player incorporado do YouTube.'
                  : ev.data === 100
                  ? 'Vídeo indisponível ou privado.'
                  : 'Não foi possível reproduzir esta faixa.';
              setPlayerError(msg);
              onErrorRef.current?.(ev.data);
            },
          },
        });
        playerRef.current = instance;
        hardenYouTubeIframe(instance);
      })
      .catch(() => {
        if (!cancelled) {
          clearAutoplayCheck();
          setIsBuffering(false);
          setIsPlaying(false);
          setPlayerError('Falha ao carregar o player oficial do YouTube.');
          onErrorRef.current?.(-1);
        }
      });

    return () => {
      cancelled = true;
      clearAutoplayCheck();
    };
  }, [videoId, embedHost, reloadTick, clearAutoplayCheck, scheduleAutoplayCheck]);

  useEffect(() => {
    if (!isPlaying) return;
    const sampleProgress = () => {
      const p = playerRef.current;
      if (!p || !readyRef.current) return;
      try {
        const cur = Number(p.getCurrentTime() || 0);
        const dur = Number(p.getDuration() || 0);
        if (Number.isFinite(cur)) {
          setCurrentSec((prev) => (Math.abs(prev - cur) >= 0.25 ? cur : prev));
        }
        if (Number.isFinite(dur) && dur > 0) {
          setDurationSec((prev) => (Math.abs(prev - dur) >= 0.5 ? dur : prev));
        }
      } catch {
        // Ignore transient iframe read errors
      }
    };
    sampleProgress();
    const timer = window.setInterval(sampleProgress, 500);
    return () => window.clearInterval(timer);
  }, [isPlaying]);

  useEffect(() => {
    if (playerRef.current && readyRef.current) {
      try {
        playerRef.current.setVolume(Math.max(0, Math.min(100, volume)));
      } catch {
        // Ignore
      }
    }
  }, [volume]);

  useEffect(() => {
    return () => {
      clearAutoplayCheck();
      readyRef.current = false;
      activeVideoRef.current = null;
      try {
        playerRef.current?.destroy();
      } catch {
        // Ignore cleanup errors
      }
      playerRef.current = null;
    };
  }, [clearAutoplayCheck]);

  const play = useCallback(() => {
    const p = playerRef.current;
    if (!p || !readyRef.current) {
      setReloadTick((t) => t + 1);
      return;
    }
    try {
      setNeedsUserPlay(false);
      setIsBuffering(true);
      p.playVideo();
      scheduleAutoplayCheck();
    } catch {
      setIsBuffering(false);
    }
  }, [scheduleAutoplayCheck]);

  const togglePlay = useCallback(() => {
    const p = playerRef.current;
    if (!p || !readyRef.current) {
      if (playerError) setReloadTick((t) => t + 1);
      return;
    }
    try {
      const st = p.getPlayerState();
      if (st === 1) {
        clearAutoplayCheck();
        p.pauseVideo();
      } else {
        setNeedsUserPlay(false);
        setIsBuffering(true);
        p.playVideo();
        scheduleAutoplayCheck();
      }
    } catch {
      // Ignore
    }
  }, [clearAutoplayCheck, playerError, scheduleAutoplayCheck]);

  const pause = useCallback(() => {
    const p = playerRef.current;
    if (!p || !readyRef.current) return;
    try {
      clearAutoplayCheck();
      p.pauseVideo();
    } catch {
      // Ignore
    }
  }, [clearAutoplayCheck]);

  const seekTo = useCallback((seconds: number) => {
    const p = playerRef.current;
    if (!p || !readyRef.current) return;
    const target = Math.max(0, seconds);
    try {
      p.seekTo(target, true);
      setCurrentSec(target);
    } catch {
      // Ignore
    }
  }, []);

  const retry = useCallback(() => {
    nocookieTriedRef.current = null;
    setPlayerError(null);
    setErrorCode(null);
    setNeedsUserPlay(false);
    setEmbedHost((prev) =>
      prev === 'https://www.youtube.com' ? 'https://www.youtube-nocookie.com' : 'https://www.youtube.com'
    );
    setReloadTick((t) => t + 1);
  }, []);

  return {
    containerRef,
    isPlaying,
    isBuffering,
    needsUserPlay,
    currentSec,
    durationSec,
    playerError,
    errorCode,
    embedHost,
    play,
    togglePlay,
    pause,
    seekTo,
    retry,
  };
}
