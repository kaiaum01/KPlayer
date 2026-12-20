import React, { forwardRef, useCallback, useEffect, useImperativeHandle, useRef, useState } from 'react';
import {
  ArrowLeft,
  Check,
  ChevronDown,
  ChevronRight,
  Copy,
  Loader2,
  Send,
  Square,
  Terminal,
  Trash2,
} from 'lucide-react';
import type { KpTheme } from '../themes';
import type { LanguageCode } from '../types';
import type { R36SButton } from './R36SControls';
import { HeaderBar } from './HeaderBar';
import { ModernBackdrop, rgbToRgba, themeHairline } from './R36SIcons';

export interface AiConsoleScreenHandle {
  handleButton: (btn: R36SButton) => void;
}

interface AiConsoleScreenProps {
  theme: KpTheme;
  language: LanguageCode;
  locationLabel: string;
  toast?: string | null;
  onBack: () => void;
}

interface ChatMessage {
  id: string;
  role: 'user' | 'assistant';
  content: string;
  reasoning?: string;
  model?: string;
  createdAt: number;
  error?: boolean;
}

interface AiStatus {
  configured: boolean;
  model: string;
  provider: string;
}

const STORAGE_KEY = 'kp_ai_console_messages';
const MAX_STORED_MESSAGES = 40;

const QUICK_PROMPTS_PT = [
  'Recomende 5 músicas lo-fi ou synthwave para ouvir no R36S',
  'Como organizar minhas músicas, letras .lrc e listas M3U no cartão SD?',
  'Explique em 3 linhas como funciona o login por QR no YouTube',
  'Me dê uma dica rápida de jogo retrô para jogar hoje',
];

const QUICK_PROMPTS_EN = [
  'Recommend 5 lo-fi or synthwave tracks to play on R36S',
  'How should I organize music, .lrc lyrics and M3U lists on my SD card?',
  'Explain in 3 lines how QR code sign-in works',
  'Suggest a classic retro game to play tonight',
];

function loadMessages(): ChatMessage[] {
  try {
    const raw = window.localStorage.getItem(STORAGE_KEY);
    if (!raw) return [];
    const parsed = JSON.parse(raw);
    if (!Array.isArray(parsed)) return [];
    return parsed
      .filter(
        (m): m is ChatMessage =>
          Boolean(m) &&
          typeof m.id === 'string' &&
          (m.role === 'user' || m.role === 'assistant') &&
          typeof m.content === 'string'
      )
      .slice(-MAX_STORED_MESSAGES);
  } catch {
    return [];
  }
}

function saveMessages(messages: ChatMessage[]): void {
  try {
    window.localStorage.setItem(STORAGE_KEY, JSON.stringify(messages.slice(-MAX_STORED_MESSAGES)));
  } catch {
    // Ignore storage quota errors
  }
}

export const AiConsoleScreen = forwardRef<AiConsoleScreenHandle, AiConsoleScreenProps>(
  ({ theme, language, locationLabel, toast, onBack }, ref) => {
    const isEn = language === 1;
    const [status, setStatus] = useState<AiStatus | null>(null);
    const [messages, setMessages] = useState<ChatMessage[]>(() => loadMessages());
    const [draft, setDraft] = useState('');
    const [sending, setSending] = useState(false);
    const [errorBanner, setErrorBanner] = useState<string | null>(null);
    const [copiedId, setCopiedId] = useState<string | null>(null);
    const [openReasoningIds, setOpenReasoningIds] = useState<Record<string, boolean>>({});
    const [promptIdx, setPromptIdx] = useState(0);

    const scrollRef = useRef<HTMLDivElement>(null);
    const inputRef = useRef<HTMLTextAreaElement>(null);
    const abortRef = useRef<AbortController | null>(null);

    const quickPrompts = isEn ? QUICK_PROMPTS_EN : QUICK_PROMPTS_PT;

    useEffect(() => {
      let active = true;
      fetch('/api/ai/status')
        .then((r) => (r.ok ? r.json() : null))
        .then((data) => {
          if (active && data && typeof data.configured === 'boolean') {
            setStatus({
              configured: data.configured,
              model: String(data.model || 'nvidia/nemotron-3-ultra-550b-a55b'),
              provider: String(data.provider || 'NVIDIA NIM'),
            });
          }
        })
        .catch(() => {
          // Keep status null if server unreachable
        });
      return () => {
        active = false;
      };
    }, []);

    useEffect(() => {
      saveMessages(messages);
      const el = scrollRef.current;
      if (el) {
        el.scrollTop = el.scrollHeight;
      }
    }, [messages, sending]);

    useEffect(() => {
      return () => {
        abortRef.current?.abort();
      };
    }, []);

    const clearHistory = useCallback(() => {
      abortRef.current?.abort();
      setSending(false);
      setMessages([]);
      setErrorBanner(null);
      setOpenReasoningIds({});
    }, []);

    const sendMessage = useCallback(
      async (overrideText?: string) => {
        const text = (overrideText ?? draft).trim();
        if (!text || sending) return;

        setErrorBanner(null);
        const userMsg: ChatMessage = {
          id: `u-${Date.now()}`,
          role: 'user',
          content: text,
          createdAt: Date.now(),
        };

        const historyForApi = [...messages.filter((m) => !m.error), userMsg]
          .slice(-24)
          .map((m) => ({ role: m.role, content: m.content }));

        setMessages((prev) => [...prev, userMsg].slice(-MAX_STORED_MESSAGES));
        if (overrideText === undefined) setDraft('');
        setSending(true);

        const controller = new AbortController();
        abortRef.current = controller;

        try {
          const response = await fetch('/api/ai/chat', {
            method: 'POST',
            signal: controller.signal,
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify({
              messages: historyForApi,
              temperature: 0.5,
              maxTokens: 1024,
            }),
          });

          const data = (await response.json().catch(() => null)) as {
            ok?: boolean;
            reply?: string;
            reasoning?: string;
            model?: string;
            code?: string;
            error?: string;
          } | null;

          if (!response.ok || !data?.ok || !data.reply) {
            const errMsg =
              data?.error ||
              (isEn ? 'Could not get a response from the NVIDIA API.' : 'Não foi possível obter resposta da API NVIDIA.');
            setErrorBanner(errMsg);
            if (data?.code === 'missing_key') {
              setStatus((prev) => ({
                configured: false,
                model: prev?.model || 'nvidia/nemotron-3-ultra-550b-a55b',
                provider: prev?.provider || 'NVIDIA NIM',
              }));
            }
            setMessages((prev) =>
              [
                ...prev,
                {
                  id: `e-${Date.now()}`,
                  role: 'assistant' as const,
                  content: errMsg,
                  createdAt: Date.now(),
                  error: true,
                },
              ].slice(-MAX_STORED_MESSAGES)
            );
            return;
          }

          setMessages((prev) =>
            [
              ...prev,
              {
                id: `a-${Date.now()}`,
                role: 'assistant' as const,
                content: data.reply as string,
                reasoning: data.reasoning,
                model: data.model,
                createdAt: Date.now(),
              },
            ].slice(-MAX_STORED_MESSAGES)
          );
          setStatus((prev) => ({
            configured: true,
            model: data.model || prev?.model || 'nvidia/nemotron-3-ultra-550b-a55b',
            provider: prev?.provider || 'NVIDIA NIM',
          }));
        } catch (err) {
          if (controller.signal.aborted) {
            return;
          }
          const errMsg =
            err instanceof Error
              ? err.message
              : isEn
                ? 'Connection failed while calling NVIDIA API.'
                : 'Falha de conexão ao chamar a API NVIDIA.';
          setErrorBanner(errMsg);
        } finally {
          if (abortRef.current === controller) {
            abortRef.current = null;
          }
          setSending(false);
        }
      },
      [draft, sending, messages, isEn]
    );

    const stopGeneration = useCallback(() => {
      abortRef.current?.abort();
      abortRef.current = null;
      setSending(false);
    }, []);

    const copyReply = useCallback(async (id: string, text: string) => {
      try {
        await navigator.clipboard.writeText(text);
        setCopiedId(id);
        window.setTimeout(() => setCopiedId((curr) => (curr === id ? null : curr)), 1600);
      } catch {
        // Ignore clipboard errors
      }
    }, []);

    useImperativeHandle(
      ref,
      () => ({
        handleButton: (btn: R36SButton) => {
          if (btn === 'A') {
            if (sending) {
              stopGeneration();
              return;
            }
            onBack();
            return;
          }
          if (btn === 'Y') {
            clearHistory();
            return;
          }
          if (btn === 'UP') {
            if (messages.length === 0) {
              setPromptIdx((i) => (i - 1 + quickPrompts.length) % quickPrompts.length);
            } else {
              scrollRef.current?.scrollBy({ top: -110, behavior: 'smooth' });
            }
            return;
          }
          if (btn === 'DOWN') {
            if (messages.length === 0) {
              setPromptIdx((i) => (i + 1) % quickPrompts.length);
            } else {
              scrollRef.current?.scrollBy({ top: 110, behavior: 'smooth' });
            }
            return;
          }
          if (btn === 'B') {
            if (messages.length === 0 && !draft.trim()) {
              sendMessage(quickPrompts[promptIdx]);
            } else {
              inputRef.current?.focus();
            }
          }
        },
      }),
      [sending, stopGeneration, onBack, clearHistory, messages.length, quickPrompts, draft, sendMessage, promptIdx]
    );

    const modelLabel = status?.model || 'nvidia/nemotron-3-ultra-550b-a55b';
    const hairline = themeHairline(theme);

    return (
      <div
        className="relative flex flex-col w-full h-full overflow-hidden select-text"
        style={{ backgroundColor: theme.bg, color: theme.text }}
      >
        <ModernBackdrop theme={theme} />

        <HeaderBar
          theme={theme}
          section={isEn ? 'AI Console' : 'Console IA'}
          location={locationLabel}
        />

        {/* Console Subheader */}
        <div
          className="relative z-10 px-3 py-2 flex items-center justify-between gap-2 shrink-0"
          style={{
            backgroundColor: theme.panel,
            borderBottom: `1px solid ${hairline}`,
          }}
        >
          <div className="flex items-center gap-2 min-w-0">
            <button
              type="button"
              onClick={onBack}
              style={{ border: `1px solid ${hairline}`, color: theme.text }}
              className="p-1 rounded-md hover:bg-white/5 cursor-pointer transition-colors shrink-0"
              title={isEn ? 'Back (A)' : 'Voltar (A)'}
              aria-label={isEn ? 'Back' : 'Voltar'}
            >
              <ArrowLeft size={14} />
            </button>
            <Terminal size={15} style={{ color: theme.accent }} className="shrink-0" />
            <span className="text-[12px] font-bold truncate">{modelLabel}</span>
            <span className="text-[11px] truncate hidden sm:inline" style={{ color: theme.muted }}>
              · NVIDIA NIM
            </span>
          </div>
          <div className="flex items-center gap-1.5 shrink-0">
            <button
              type="button"
              onClick={clearHistory}
              disabled={messages.length === 0 && !sending}
              style={{
                border: `1px solid ${hairline}`,
                color: messages.length === 0 && !sending ? theme.muted : theme.text,
              }}
              className="px-2 py-1 rounded-md text-[11px] font-semibold flex items-center gap-1 hover:bg-white/5 disabled:opacity-45 cursor-pointer transition-colors"
              title={isEn ? 'Clear chat (Y)' : 'Limpar conversa (Y)'}
            >
              <Trash2 size={12} />
              <span>{isEn ? 'Clear' : 'Limpar'}</span>
            </button>
          </div>
        </div>

        {toast && (
          <div
            className="relative z-10 mx-3 mt-2 px-3 py-1.5 rounded-md text-[11px] font-semibold shrink-0"
            style={{
              backgroundColor: rgbToRgba(theme.accent, 0.14),
              border: `1px solid ${rgbToRgba(theme.accent, 0.4)}`,
              color: theme.text,
            }}
          >
            {toast}
          </div>
        )}

        {/* Missing Key Notice (no API key input UI per security & env guidelines) */}
        {status && !status.configured && (
          <div
            className="relative z-10 mx-3 mt-2.5 px-3 py-2 rounded-lg text-[11.5px] leading-snug shrink-0"
            style={{
              backgroundColor: rgbToRgba(theme.accent, 0.08),
              border: `1px solid ${rgbToRgba(theme.accent, 0.3)}`,
              color: theme.text,
            }}
          >
            {isEn ? (
              <>
                Configure <strong>NVIDIA_API_KEY</strong> in the server Secrets / environment to enable live replies from <strong>{modelLabel}</strong>.
              </>
            ) : (
              <>
                Configure a variável <strong>NVIDIA_API_KEY</strong> nos Secrets do servidor para ativar as respostas ao vivo do <strong>{modelLabel}</strong>.
              </>
            )}
          </div>
        )}

        {/* Messages / Empty Quick Prompts */}
        <div
          ref={scrollRef}
          className="relative z-10 flex-1 min-h-0 overflow-y-auto px-3 py-3 flex flex-col gap-2.5"
        >
          {messages.length === 0 ? (
            <div className="flex-1 flex flex-col justify-center gap-3 max-w-2xl mx-auto w-full py-2">
              <div className="space-y-1">
                <h2 className="text-[16px] font-bold tracking-tight" style={{ color: theme.text }}>
                  {isEn ? 'K Player AI Console' : 'Console IA do K Player'}
                </h2>
                <p className="text-[12px] leading-relaxed" style={{ color: theme.muted }}>
                  {isEn
                    ? 'Connected through the server proxy to NVIDIA Build (Nemotron 3 Ultra). Ask anything or pick a shortcut below.'
                    : 'Conectado pelo servidor ao endpoint NVIDIA Build (Nemotron 3 Ultra). Digite uma pergunta ou escolha um atalho abaixo.'}
                </p>
              </div>

              <div className="grid grid-cols-1 sm:grid-cols-2 gap-2">
                {quickPrompts.map((prompt, idx) => {
                  const focused = idx === promptIdx;
                  return (
                    <button
                      key={prompt}
                      type="button"
                      onMouseEnter={() => setPromptIdx(idx)}
                      onClick={() => sendMessage(prompt)}
                      style={{
                        backgroundColor: focused ? rgbToRgba(theme.accent, 0.12) : theme.panel,
                        border: `1px solid ${focused ? theme.accent : hairline}`,
                        color: theme.text,
                      }}
                      className="text-left px-3 py-2.5 rounded-lg text-[11.5px] leading-snug font-medium cursor-pointer transition-colors"
                    >
                      {prompt}
                    </button>
                  );
                })}
              </div>
            </div>
          ) : (
            messages.map((msg) => {
              const isUser = msg.role === 'user';
              const reasoningOpen = Boolean(openReasoningIds[msg.id]);
              return (
                <div
                  key={msg.id}
                  className={`flex flex-col ${isUser ? 'items-end' : 'items-start'}`}
                >
                  <div
                    style={{
                      backgroundColor: isUser
                        ? theme.accent
                        : msg.error
                          ? 'rgba(220, 68, 55, 0.12)'
                          : theme.panel,
                      color: isUser ? theme.bg : theme.text,
                      border: isUser
                        ? 'none'
                        : `1px solid ${msg.error ? 'rgba(220, 68, 55, 0.35)' : hairline}`,
                    }}
                    className="max-w-[92%] sm:max-w-[82%] rounded-xl px-3 py-2 text-[12.5px] leading-relaxed"
                  >
                    {!isUser && !msg.error && (
                      <div className="flex items-center justify-between gap-3 mb-1">
                        <span className="text-[10px] font-semibold" style={{ color: theme.accent }}>
                          Nemotron 3
                        </span>
                        <button
                          type="button"
                          onClick={() => copyReply(msg.id, msg.content)}
                          style={{ color: theme.muted }}
                          className="inline-flex items-center gap-1 text-[10px] font-semibold hover:text-white cursor-pointer"
                          title={isEn ? 'Copy reply' : 'Copiar resposta'}
                        >
                          {copiedId === msg.id ? <Check size={11} /> : <Copy size={11} />}
                          <span>{copiedId === msg.id ? (isEn ? 'Copied' : 'Copiado') : isEn ? 'Copy' : 'Copiar'}</span>
                        </button>
                      </div>
                    )}

                    {msg.reasoning && (
                      <div className="mb-1.5">
                        <button
                          type="button"
                          onClick={() =>
                            setOpenReasoningIds((prev) => ({ ...prev, [msg.id]: !prev[msg.id] }))
                          }
                          style={{ color: theme.muted }}
                          className="inline-flex items-center gap-1 text-[10.5px] font-semibold hover:text-white cursor-pointer"
                        >
                          {reasoningOpen ? <ChevronDown size={12} /> : <ChevronRight size={12} />}
                          <span>{isEn ? 'Reasoning' : 'Raciocínio'}</span>
                        </button>
                        {reasoningOpen && (
                          <div
                            style={{
                              backgroundColor: theme.bg,
                              border: `1px solid ${hairline}`,
                              color: theme.muted,
                            }}
                            className="mt-1 p-2 rounded-md text-[11px] leading-relaxed whitespace-pre-wrap font-mono"
                          >
                            {msg.reasoning}
                          </div>
                        )}
                      </div>
                    )}

                    <div className="whitespace-pre-wrap break-words">{msg.content}</div>
                  </div>
                </div>
              );
            })
          )}

          {sending && (
            <div className="flex items-start">
              <div
                style={{
                  backgroundColor: theme.panel,
                  border: `1px solid ${hairline}`,
                  color: theme.muted,
                }}
                className="inline-flex items-center gap-2 rounded-xl px-3 py-2 text-[12px]"
              >
                <Loader2 size={13} className="animate-spin" style={{ color: theme.accent }} />
                <span>{isEn ? 'Generating response...' : 'Gerando resposta...'}</span>
              </div>
            </div>
          )}
        </div>

        {/* Inline Error Toast */}
        {errorBanner && messages.length === 0 && (
          <div className="relative z-10 px-3 pb-1 text-[11px] text-red-400 truncate">
            {errorBanner}
          </div>
        )}

        {/* Composer */}
        <form
          onSubmit={(e) => {
            e.preventDefault();
            sendMessage();
          }}
          className="relative z-10 px-3 py-2.5 flex items-end gap-2 shrink-0"
          style={{
            backgroundColor: theme.panel,
            borderTop: `1px solid ${hairline}`,
          }}
        >
          <textarea
            ref={inputRef}
            value={draft}
            onChange={(e) => setDraft(e.target.value)}
            onKeyDown={(e) => {
              if (e.key === 'Enter' && !e.shiftKey) {
                e.preventDefault();
                sendMessage();
              }
            }}
            rows={1}
            maxLength={4000}
            placeholder={
              isEn ? 'Type a command or question... (Enter to send)' : 'Digite um comando ou pergunta... (Enter envia)'
            }
            style={{
              backgroundColor: theme.bg,
              color: theme.text,
              border: `1px solid ${hairline}`,
            }}
            className="flex-1 min-h-[38px] max-h-24 resize-none rounded-lg px-3 py-2 text-[12.5px] leading-snug focus:outline-none focus:border-[#20d37a]"
          />

          {sending ? (
            <button
              type="button"
              onClick={stopGeneration}
              style={{
                backgroundColor: theme.elevated,
                border: `1px solid ${hairline}`,
                color: theme.text,
              }}
              className="h-[38px] px-3 rounded-lg text-[12px] font-bold inline-flex items-center gap-1.5 cursor-pointer shrink-0"
            >
              <Square size={12} fill="currentColor" />
              <span>{isEn ? 'Stop' : 'Parar'}</span>
            </button>
          ) : (
            <button
              type="submit"
              disabled={!draft.trim()}
              style={{
                backgroundColor: theme.accent,
                color: theme.bg,
              }}
              className="h-[38px] px-3.5 rounded-lg text-[12px] font-bold inline-flex items-center gap-1.5 disabled:opacity-40 cursor-pointer shrink-0 hover:brightness-110 transition-all"
            >
              <Send size={13} />
              <span>{isEn ? 'Send' : 'Enviar'}</span>
            </button>
          )}
        </form>
      </div>
    );
  }
);

AiConsoleScreen.displayName = 'AiConsoleScreen';
