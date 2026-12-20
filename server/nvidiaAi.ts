import type { Express, Request, Response } from 'express';

const NVIDIA_BASE_URL = 'https://integrate.api.nvidia.com/v1';
const DEFAULT_NVIDIA_MODEL = 'nvidia/nemotron-3-ultra-550b-a55b';
const MAX_MESSAGES = 24;
const MAX_CONTENT_CHARS = 4000;
const REQUEST_TIMEOUT_MS = 60_000;
const RATE_LIMIT_WINDOW_MS = 60_000;
const RATE_LIMIT_MAX_REQUESTS = 20;

const SYSTEM_PROMPT =
  'Você é o Console IA integrado ao K Player (central de mídia nativa para R36S). ' +
  'Responda de forma clara, direta, prática e bem organizada no idioma do usuário (português do Brasil por padrão). ' +
  'Ajude com música, filmes, podcasts, dúvidas técnicas, programação, jogos retrô e configuração do R36S. ' +
  'Use texto simples e limpo, sem exageros.';

interface ChatMessageInput {
  role: 'user' | 'assistant';
  content: string;
}

const rateBuckets = new Map<string, { count: number; resetAt: number }>();

function getClientKey(req: Request): string {
  const fwd = req.headers['x-forwarded-for'];
  if (typeof fwd === 'string' && fwd.trim()) {
    return fwd.split(',')[0].trim();
  }
  return req.socket.remoteAddress || 'local';
}

function checkRateLimit(req: Request): boolean {
  const key = getClientKey(req);
  const now = Date.now();
  const entry = rateBuckets.get(key);
  if (!entry || now >= entry.resetAt) {
    rateBuckets.set(key, { count: 1, resetAt: now + RATE_LIMIT_WINDOW_MS });
    return true;
  }
  if (entry.count >= RATE_LIMIT_MAX_REQUESTS) {
    return false;
  }
  entry.count += 1;
  return true;
}

function resolveModel(): string {
  const envModel = (process.env.NVIDIA_AI_MODEL || '').trim();
  if (/^[a-zA-Z0-9._:/-]{3,120}$/.test(envModel)) {
    return envModel;
  }
  return DEFAULT_NVIDIA_MODEL;
}

function getApiKey(): string {
  return (process.env.NVIDIA_API_KEY || '').trim();
}

function sanitizeMessages(raw: unknown): ChatMessageInput[] | null {
  if (!Array.isArray(raw) || raw.length === 0) return null;
  const trimmed = raw.slice(-MAX_MESSAGES);
  const out: ChatMessageInput[] = [];
  for (const item of trimmed) {
    if (!item || typeof item !== 'object') return null;
    const rec = item as { role?: unknown; content?: unknown };
    const role = rec.role;
    const content = typeof rec.content === 'string' ? rec.content.trim() : '';
    if ((role !== 'user' && role !== 'assistant') || !content) return null;
    out.push({
      role,
      content: content.slice(0, MAX_CONTENT_CHARS),
    });
  }
  if (out.length === 0 || out[out.length - 1].role !== 'user') return null;
  return out;
}

function clampNumber(raw: unknown, fallback: number, min: number, max: number): number {
  const n = typeof raw === 'number' ? raw : Number(raw);
  if (!Number.isFinite(n)) return fallback;
  return Math.min(max, Math.max(min, n));
}

export function registerNvidiaAiRoutes(app: Express): void {
  app.get('/api/ai/status', (_req: Request, res: Response) => {
    res.json({
      ok: true,
      configured: Boolean(getApiKey()),
      model: resolveModel(),
      provider: 'NVIDIA NIM',
    });
  });

  app.post('/api/ai/chat', async (req: Request, res: Response) => {
    const apiKey = getApiKey();
    const model = resolveModel();

    if (!apiKey) {
      return res.status(503).json({
        ok: false,
        code: 'missing_key',
        model,
        error: 'A chave NVIDIA_API_KEY ainda não está configurada nos Secrets do servidor.',
      });
    }

    if (!checkRateLimit(req)) {
      return res.status(429).json({
        ok: false,
        code: 'rate_limited',
        error: 'Muitas mensagens em sequência. Aguarde um instante e tente novamente.',
      });
    }

    const body = (req.body && typeof req.body === 'object' ? req.body : {}) as {
      messages?: unknown;
      temperature?: unknown;
      maxTokens?: unknown;
    };

    const messages = sanitizeMessages(body.messages);
    if (!messages) {
      return res.status(400).json({
        ok: false,
        code: 'invalid_request',
        error: 'Envie ao menos uma mensagem de texto válida.',
      });
    }

    const temperature = clampNumber(body.temperature, 0.5, 0, 1.2);
    const maxTokens = Math.round(clampNumber(body.maxTokens, 1024, 64, 2048));

    const controller = new AbortController();
    const timer = setTimeout(() => controller.abort(), REQUEST_TIMEOUT_MS);
    const onClose = () => {
      if (!res.writableEnded) controller.abort();
    };
    res.on('close', onClose);

    try {
      const upstream = await fetch(`${NVIDIA_BASE_URL}/chat/completions`, {
        method: 'POST',
        signal: controller.signal,
        headers: {
          Authorization: `Bearer ${apiKey}`,
          'Content-Type': 'application/json',
          Accept: 'application/json',
        },
        body: JSON.stringify({
          model,
          messages: [{ role: 'system', content: SYSTEM_PROMPT }, ...messages],
          temperature,
          top_p: 0.95,
          max_tokens: maxTokens,
        }),
      });

      const rawText = await upstream.text();
      let parsed: {
        choices?: Array<{
          message?: {
            content?: string | null;
            reasoning_content?: string | null;
          };
        }>;
        usage?: {
          prompt_tokens?: number;
          completion_tokens?: number;
          total_tokens?: number;
        };
        error?: { message?: string } | string;
        detail?: string;
        model?: string;
      } | null = null;

      try {
        parsed = JSON.parse(rawText);
      } catch {
        parsed = null;
      }

      if (!upstream.ok) {
        const upstreamMsg =
          (parsed && typeof parsed.error === 'object' && parsed.error?.message) ||
          (parsed && typeof parsed.error === 'string' && parsed.error) ||
          (parsed && typeof parsed.detail === 'string' && parsed.detail) ||
          '';

        if (upstream.status === 401 || upstream.status === 403) {
          return res.status(502).json({
            ok: false,
            code: 'auth_failed',
            error: 'A chave NVIDIA_API_KEY foi recusada pela API da NVIDIA. Verifique se ela é válida e está ativa.',
          });
        }
        if (upstream.status === 429) {
          return res.status(429).json({
            ok: false,
            code: 'upstream_rate_limit',
            error: 'Limite temporário da API NVIDIA atingido. Tente novamente em alguns segundos.',
          });
        }
        if (upstream.status === 404) {
          return res.status(502).json({
            ok: false,
            code: 'model_not_found',
            error: `Modelo não encontrado na conta NVIDIA (${model}).`,
          });
        }
        return res.status(502).json({
          ok: false,
          code: 'upstream_error',
          error: upstreamMsg
            ? `Erro da API NVIDIA (${upstream.status}): ${upstreamMsg.slice(0, 220)}`
            : `A API NVIDIA retornou erro HTTP ${upstream.status}.`,
        });
      }

      const firstMessage = parsed?.choices?.[0]?.message;
      const reply = typeof firstMessage?.content === 'string' ? firstMessage.content.trim() : '';
      const reasoning =
        typeof firstMessage?.reasoning_content === 'string' ? firstMessage.reasoning_content.trim() : '';

      if (!reply) {
        return res.status(502).json({
          ok: false,
          code: 'empty_reply',
          error: 'O modelo não retornou texto na resposta. Tente reformular sua pergunta.',
        });
      }

      return res.json({
        ok: true,
        reply,
        ...(reasoning ? { reasoning } : {}),
        model: parsed?.model || model,
        usage: parsed?.usage || undefined,
      });
    } catch (err) {
      if (controller.signal.aborted) {
        if (res.writableEnded) return;
        return res.status(504).json({
          ok: false,
          code: 'timeout',
          error: 'A API NVIDIA demorou mais de 60 segundos para responder. Tente uma pergunta mais curta.',
        });
      }
      const message = err instanceof Error ? err.message : 'Falha de conexão';
      return res.status(502).json({
        ok: false,
        code: 'network_error',
        error: `Não foi possível conectar à API NVIDIA: ${message.slice(0, 180)}`,
      });
    } finally {
      clearTimeout(timer);
      res.off('close', onClose);
    }
  });
}
