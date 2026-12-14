import { useEffect, useState } from 'react';
import { ExternalLink, Loader2, RefreshCw, ShieldCheck, X } from 'lucide-react';
import { pollYtQrLogin, startYtQrLogin } from './api';
import type { YtAuthUser, YtQrFlow } from './types';
import { safeExternalUrl } from './urlParser';
import { tr } from '../i18n';
import type { KpTheme } from '../themes';
import type { LanguageCode } from '../types';
import { rgbToRgba, themeHairline } from '../components/R36SIcons';

interface Props {
  theme: KpTheme;
  language: LanguageCode;
  configured: boolean;
  onClose: () => void;
  onAuthorized: (sessionToken: string, user: YtAuthUser) => void;
}

export function QrLoginModal({ theme, language, configured, onClose, onAuthorized }: Props) {
  const [flow, setFlow] = useState<YtQrFlow | null>(null);
  const [loading, setLoading] = useState(false);
  const [needsSetup, setNeedsSetup] = useState(!configured);
  const [error, setError] = useState<string | null>(null);
  const [statusText, setStatusText] = useState(tr('Escaneie o QR Code com o celular e autorize sua conta Google.', language));
  const [secondsLeft, setSecondsLeft] = useState(0);
  const [expired, setExpired] = useState(false);

  const startFlow = async () => {
    setLoading(true);
    setError(null);
    setExpired(false);
    const res = await startYtQrLogin();
    setLoading(false);
    if (!res.ok) {
      if (res.needsSetup) setNeedsSetup(true);
      setError(res.error);
      return;
    }
    setNeedsSetup(false);
    setFlow(res.flow);
    setSecondsLeft(res.flow.expiresIn);
    setStatusText(tr('Aguardando confirmação no celular...', language));
  };

  useEffect(() => {
    if (configured) {
      void startFlow();
    }
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [configured]);

  useEffect(() => {
    if (!flow) return;
    let cancelled = false;
    let pollTimer: number | null = null;
    let currentInterval = Math.max(5, flow.interval) * 1000;
    const deadline = Date.now() + flow.expiresIn * 1000;

    const tick = window.setInterval(() => {
      const left = Math.max(0, Math.ceil((deadline - Date.now()) / 1000));
      setSecondsLeft(left);
      if (left === 0) {
        setExpired(true);
        setStatusText(tr('Código expirado. Gere um novo QR Code.', language));
      }
    }, 1000);

    const schedulePoll = (delayMs: number) => {
      if (cancelled) return;
      pollTimer = window.setTimeout(async () => {
        if (cancelled || Date.now() >= deadline) return;
        try {
          const result = await pollYtQrLogin(flow.flowId);
          if (cancelled) return;
          if (result.status === 'authorized' && result.sessionToken && result.user) {
            onAuthorized(result.sessionToken, result.user);
            return;
          }
          if (result.status === 'denied') {
            setExpired(true);
            setError(tr('Acesso negado na conta Google.', language));
            return;
          }
          if (result.status === 'expired' || result.status === 'invalid') {
            setExpired(true);
            setStatusText(tr('Código expirado. Gere um novo QR Code.', language));
            return;
          }
          if (result.interval) {
            currentInterval = Math.max(5, result.interval) * 1000;
          }
        } catch {
          // Transient poll errors retry on the next tick
        }
        schedulePoll(currentInterval);
      }, delayMs);
    };

    schedulePoll(currentInterval);

    return () => {
      cancelled = true;
      window.clearInterval(tick);
      if (pollTimer !== null) window.clearTimeout(pollTimer);
    };
  }, [flow, language, onAuthorized]);

  const mm = String(Math.floor(secondsLeft / 60)).padStart(2, '0');
  const ss = String(secondsLeft % 60).padStart(2, '0');

  return (
    <div
      role="dialog"
      aria-modal="true"
      aria-label={tr('Conectar conta Google', language)}
      className="absolute inset-0 z-40 flex items-center justify-center p-4"
      style={{ backgroundColor: 'rgba(0,0,0,0.82)', backdropFilter: 'blur(8px)' }}
      onClick={onClose}
    >
      <div
        className="w-full max-w-[460px] rounded-2xl p-5 flex flex-col gap-4"
        style={{
          backgroundColor: theme.panel,
          border: `1px solid ${themeHairline(theme)}`,
          color: theme.text,
        }}
        onClick={(e) => e.stopPropagation()}
      >
        <div className="flex items-start justify-between gap-3">
          <div>
            <h2 className="text-base font-bold tracking-tight">
              {tr('Conectar conta Google', language)}
            </h2>
            <p className="text-xs mt-0.5" style={{ color: theme.muted }}>
              {tr('Login por QR Code para acessar suas playlists e músicas curtidas', language)}
            </p>
          </div>
          <button
            type="button"
            onClick={onClose}
            aria-label={tr('Fechar', language)}
            className="min-h-[36px] min-w-[36px] flex items-center justify-center rounded-lg cursor-pointer hover:brightness-125"
            style={{ backgroundColor: theme.elevated, color: theme.text }}
          >
            <X size={16} />
          </button>
        </div>

        {needsSetup ? (
          <div
            className="rounded-xl p-4 flex flex-col gap-3 text-xs leading-relaxed"
            style={{
              backgroundColor: theme.elevated,
              border: `1px solid ${themeHairline(theme)}`,
            }}
          >
            <p className="font-semibold text-sm" style={{ color: theme.text }}>
              {tr('Configuração necessária no servidor', language)}
            </p>
            <p style={{ color: theme.muted }}>
              {tr(
                'Para ativar o login oficial por QR Code do Google (OAuth 2.0 para dispositivos), crie um cliente OAuth do tipo "TVs e dispositivos de entrada limitada" no Google Cloud Console com a YouTube Data API v3 ativada.',
                language
              )}
            </p>
            <div
              className="rounded-lg p-3 font-mono text-[11px] space-y-1 select-all"
              style={{ backgroundColor: theme.bg, color: theme.accent }}
            >
              <div>GOOGLE_YOUTUBE_CLIENT_ID=...</div>
              <div>GOOGLE_YOUTUBE_CLIENT_SECRET=...</div>
              <div style={{ color: theme.muted }}>ou GOOGLE_YOUTUBE_CLIENT_JSON=...</div>
            </div>
            <p className="text-[11px]" style={{ color: theme.muted }}>
              {tr(
                'Defina essas variáveis nas configurações de segredos do servidor e tente novamente. Enquanto isso, você pode tocar qualquer link ou ID do YouTube e YouTube Music na aba Início.',
                language
              )}
            </p>
            <div className="flex items-center justify-end gap-2 pt-1">
              <button
                type="button"
                onClick={onClose}
                className="min-h-[40px] px-4 rounded-lg text-xs font-semibold cursor-pointer"
                style={{ backgroundColor: theme.bg, color: theme.text }}
              >
                {tr('Fechar', language)}
              </button>
              <button
                type="button"
                onClick={() => void startFlow()}
                className="min-h-[40px] px-4 rounded-lg text-xs font-bold cursor-pointer inline-flex items-center gap-1.5"
                style={{ backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }}
              >
                <RefreshCw size={13} />
                {tr('Verificar novamente', language)}
              </button>
            </div>
          </div>
        ) : (
          <div className="flex flex-col sm:flex-row items-center gap-4">
            <div
              className="shrink-0 w-[184px] h-[184px] rounded-xl flex items-center justify-center overflow-hidden bg-white p-2"
              style={{ border: `1px solid ${themeHairline(theme)}` }}
            >
              {loading ? (
                <Loader2 size={28} className="animate-spin text-zinc-700" />
              ) : flow?.qrDataUrl ? (
                <img
                  src={flow.qrDataUrl}
                  alt={tr('QR Code de login Google', language)}
                  className="w-full h-full object-contain"
                />
              ) : (
                <button
                  type="button"
                  onClick={() => void startFlow()}
                  className="text-xs font-semibold text-zinc-800 px-3 py-2 rounded-lg bg-zinc-200 cursor-pointer"
                >
                  {tr('Gerar QR Code', language)}
                </button>
              )}
            </div>

            <div className="flex-1 min-w-0 flex flex-col gap-3 w-full">
              {flow && (
                <>
                  <div>
                    <div className="text-[11px]" style={{ color: theme.muted }}>
                      {tr('1. Escaneie o QR ou abra o link:', language)}
                    </div>
                    <a
                      href={safeExternalUrl(flow.verificationUrl, 'https://www.youtube.com/activate')}
                      target="_blank"
                      rel="noopener noreferrer"
                      className="inline-flex items-center gap-1 text-xs font-semibold underline mt-0.5 break-all"
                      style={{ color: theme.accent }}
                    >
                      <span>{flow.verificationUrl.replace(/^https?:\/\//, '').split('?')[0]}</span>
                      <ExternalLink size={12} />
                    </a>
                  </div>

                  <div>
                    <div className="text-[11px]" style={{ color: theme.muted }}>
                      {tr('2. Digite este código:', language)}
                    </div>
                    <div
                      className="mt-1 px-3 py-2 rounded-lg text-center font-mono text-xl font-bold tracking-[0.18em] tabular-nums select-all"
                      style={{
                        backgroundColor: theme.elevated,
                        border: `1px solid ${rgbToRgba(theme.accent, 0.35)}`,
                        color: theme.text,
                      }}
                    >
                      {flow.userCode}
                    </div>
                  </div>
                </>
              )}

              <div className="flex items-start justify-between gap-2 text-[11px] tabular-nums" style={{ color: theme.muted }}>
                <span className="leading-snug">{error || statusText}</span>
                {flow && !expired && <span className="shrink-0">{mm}:{ss}</span>}
              </div>

              {(expired || error) && (
                <button
                  type="button"
                  onClick={() => void startFlow()}
                  className="min-h-[38px] px-3 rounded-lg text-xs font-bold inline-flex items-center justify-center gap-1.5 cursor-pointer"
                  style={{ backgroundColor: theme.accent, color: theme.accentFg ?? theme.bg }}
                >
                  <RefreshCw size={13} />
                  {tr('Gerar novo QR Code', language)}
                </button>
              )}
            </div>
          </div>
        )}

        <div className="flex items-center gap-2 text-[11px] pt-1" style={{ color: theme.muted }}>
          <ShieldCheck size={14} className="shrink-0" style={{ color: theme.accent }} />
          <span>{tr('Acesso somente leitura às suas playlists e curtidas. O token fica seguro no servidor.', language)}</span>
        </div>
      </div>
    </div>
  );
}
