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
  destroy: () => void;
}

interface YtNamespace {
  Player: new (
    element: HTMLElement | string,
    options: {
      videoId?: string;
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
    const timeout = window.setTimeout(() => {
      ytApiPromise = null;
      reject(new Error('yt_api_timeout'));
    }, 15_000);

    const prevReady = window.onYouTubeIframeAPIReady;
    window.onYouTubeIframeAPIReady = () => {
      window.clearTimeout(timeout);
      if (prevReady) prevReady();
      if (window.YT?.Player) resolve(window.YT);
      else reject(new Error('yt_api_missing'));
    };

    if (!existing) {
      const script = document.createElement('script');
      script.src = 'https://www.youtube.com/iframe_api';
      script.async = true;
      script.onerror = () => {
        window.clearTimeout(timeout);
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

  onEndedRef.current = onEnded;
  onErrorRef.current = onError;
  volumeRef.current = volume;

  const [isPlaying, setIsPlaying] = useState(false);
  const [isBuffering, setIsBuffering] = useState(false);
  const [currentSec, setCurrentSec] = useState(0);
  const [durationSec, setDurationSec] = useState(0);
  const [playerError, setPlayerError] = useState<string | null>(null);

  useEffect(() => {
    if (!videoId) {
      readyRef.current = false;
      activeVideoRef.current = null;
      try {
        playerRef.current?.destroy();
      } catch {
        // Ignore cleanup errors
      }
      playerRef.current = null;
      if (containerRef.current) containerRef.current.replaceChildren();
      setIsPlaying(false);
      setIsBuffering(false);
      setCurrentSec(0);
      setDurationSec(0);
      setPlayerError(null);
      return;
    }
    if (!containerRef.current) return;
    let cancelled = false;
    setPlayerError(null);

    if (playerRef.current && readyRef.current) {
      if (activeVideoRef.current !== videoId) {
        activeVideoRef.current = videoId;
        setCurrentSec(0);
        setDurationSec(0);
        setIsBuffering(true);
        try {
          playerRef.current.loadVideoById(videoId);
        } catch {
          setPlayerError('Não foi possível carregar este vídeo.');
        }
      }
      return;
    }

    void loadYouTubeIframeApi()
      .then((YT) => {
        if (cancelled || !containerRef.current) return;
        const host = containerRef.current;
        host.replaceChildren();
        const mount = document.createElement('div');
        mount.style.width = '100%';
        mount.style.height = '100%';
        host.appendChild(mount);

        activeVideoRef.current = videoId;
        setIsBuffering(true);

        const instance = new YT.Player(mount, {
          videoId,
          width: '100%',
          height: '100%',
          playerVars: {
            autoplay: 1,
            playsinline: 1,
            rel: 0,
            modestbranding: 1,
            controls: 1,
            ...(typeof window !== 'undefined' && window.location?.origin?.startsWith('http')
              ? { origin: window.location.origin }
              : {}),
          },
          events: {
            onReady: (ev) => {
              if (cancelled) return;
              readyRef.current = true;
              try {
                ev.target.setVolume(volumeRef.current);
                ev.target.playVideo();
              } catch {
                // Autoplay may wait for user interaction
              }
            },
            onStateChange: (ev) => {
              if (cancelled) return;
              const state = ev.data;
              if (state === 1) {
                setIsPlaying(true);
                setIsBuffering(false);
                setPlayerError(null);
              } else if (state === 2) {
                setIsPlaying(false);
                setIsBuffering(false);
              } else if (state === 3) {
                setIsBuffering(true);
              } else if (state === 0) {
                setIsPlaying(false);
                setIsBuffering(false);
                onEndedRef.current();
              }
            },
            onError: (ev) => {
              if (cancelled) return;
              setIsPlaying(false);
              setIsBuffering(false);
              const msg =
                ev.data === 101 || ev.data === 150
                  ? 'Este vídeo não permite reprodução incorporada.'
                  : ev.data === 100
                  ? 'Vídeo indisponível ou privado.'
                  : 'Não foi possível reproduzir esta faixa.';
              setPlayerError(msg);
              onErrorRef.current?.(ev.data);
            },
          },
        });
        playerRef.current = instance;
      })
      .catch(() => {
        if (!cancelled) {
          setIsBuffering(false);
          setPlayerError('Falha ao carregar o player oficial do YouTube.');
        }
      });

    return () => {
      cancelled = true;
    };
  }, [videoId]);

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
      readyRef.current = false;
      activeVideoRef.current = null;
      try {
        playerRef.current?.destroy();
      } catch {
        // Ignore cleanup errors
      }
      playerRef.current = null;
    };
  }, []);

  const togglePlay = useCallback(() => {
    const p = playerRef.current;
    if (!p || !readyRef.current) return;
    try {
      const st = p.getPlayerState();
      if (st === 1) p.pauseVideo();
      else p.playVideo();
    } catch {
      // Ignore
    }
  }, []);

  const pause = useCallback(() => {
    const p = playerRef.current;
    if (!p || !readyRef.current) return;
    try {
      p.pauseVideo();
    } catch {
      // Ignore
    }
  }, []);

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

  return {
    containerRef,
    isPlaying,
    isBuffering,
    currentSec,
    durationSec,
    playerError,
    togglePlay,
    pause,
    seekTo,
  };
}
