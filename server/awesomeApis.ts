import type { Express, Request, Response } from 'express';
import { execFile } from 'node:child_process';
import fs from 'node:fs/promises';
import path from 'node:path';
import { promisify } from 'node:util';

const execFileAsync = promisify(execFile);

const SAFE_POSTER_RE = /^[0-9a-f]{24}$/;

const ALLOWED_KINDS = new Set([
  'deezer',
  'mix',
  'cinema',
  'lastfm',
  'tmdb',
  'trakt',
  'tvmaze',
  'anilist',
  'openf1',
  'games',
  'wiki',
  'currency',
]);

const MISSING_KEY_MESSAGES: Record<string, string> = {
  lastfm: 'Configure LASTFM_API_KEY no servidor para usar o Last.fm.',
  tmdb: 'Configure TMDB_API_KEY no servidor para ver a ficha do filme.',
  trakt: 'Configure TRAKT_CLIENT_ID e TRAKT_ACCESS_TOKEN no servidor para consultar o histórico Trakt.',
};

function detectImageMime(buf: Buffer): string | null {
  if (buf.length >= 3 && buf[0] === 0xff && buf[1] === 0xd8 && buf[2] === 0xff) {
    return 'image/jpeg';
  }
  if (buf.length >= 8 && buf[0] === 0x89 && buf[1] === 0x50 && buf[2] === 0x4e && buf[3] === 0x47) {
    return 'image/png';
  }
  return null;
}

export interface DiscoverApiItem {
  id?: string;
  title: string;
  subtitle: string;
  badge: string;
  desc?: string;
  image?: string;
  poster?: string;
  url?: string;
  previewUrl?: string;
  rate?: number;
  code?: string;
}

export interface DiscoverApiPayload {
  ok: boolean;
  kind: string;
  query?: string;
  source?: 'cache' | 'online';
  offlineFallback?: boolean;
  date?: string;
  rates?: Record<string, number>;
  items: DiscoverApiItem[];
  error?: string;
}

export function registerAwesomeApiRoutes(app: Express, rootDir: string): void {
  const runtimeDir = path.join(rootDir, 'ports', 'kplayer');
  const scriptPath = path.join(runtimeDir, 'awesome_apis.py');
  const cacheDir = path.join(runtimeDir, 'midias', '.discover');

  app.get('/api/discover/poster/:id', async (req: Request, res: Response) => {
    const id = String(req.params.id ?? '').trim().toLowerCase();
    if (!SAFE_POSTER_RE.test(id)) {
      return res.status(400).end();
    }
    try {
      const realCache = await fs.realpath(cacheDir);
      const target = path.join(realCache, `${id}.img`);
      const realTarget = await fs.realpath(target);
      if (path.dirname(realTarget) !== realCache) {
        return res.status(403).end();
      }
      const data = await fs.readFile(realTarget);
      const mime = detectImageMime(data);
      if (!mime) {
        return res.status(415).end();
      }
      res.setHeader('Content-Type', mime);
      res.setHeader('Cache-Control', 'public, max-age=86400');
      return res.send(data);
    } catch {
      return res.status(404).end();
    }
  });

  app.get('/api/discover/:kind', async (req: Request, res: Response) => {
    const kind = String(req.params.kind ?? '').trim().toLowerCase();
    if (!ALLOWED_KINDS.has(kind)) {
      return res.status(400).json({ ok: false, error: 'Serviço inválido.' });
    }
    if (kind === 'trakt') {
      res.setHeader('Cache-Control', 'no-store');
    }

    const query = String(req.query.q ?? req.query.query ?? '').trim().slice(0, 240);
    const rawLang = String(req.query.lang ?? 'pt-BR').trim().toLowerCase().replace('_', '-');
    const langMap: Record<string, string> = {
      '0': 'pt-BR',
      pt: 'pt-BR',
      'pt-br': 'pt-BR',
      '1': 'en-US',
      en: 'en-US',
      'en-us': 'en-US',
      '2': 'es-ES',
      es: 'es-ES',
      'es-es': 'es-ES',
      '3': 'ru-RU',
      ru: 'ru-RU',
      'ru-ru': 'ru-RU',
      '4': 'fr-FR',
      fr: 'fr-FR',
      'fr-fr': 'fr-FR',
      '5': 'de-DE',
      de: 'de-DE',
      'de-de': 'de-DE',
    };
    const lang = langMap[rawLang] ?? 'pt-BR';
    const refresh = req.query.refresh === '1' || req.query.refresh === 'true';
    const args = [scriptPath, kind, `--query=${query}`, `--lang=${lang}`, '--json'];
    if (refresh) args.push('--refresh');

    let stdout = '';
    let exitCode = 0;
    try {
      const out = await execFileAsync('python3', args, {
        cwd: runtimeDir,
        timeout: 18_000,
        maxBuffer: 4 * 1024 * 1024,
      });
      stdout = out.stdout;
    } catch (err: unknown) {
      const e = err as { code?: number | string; stdout?: string; stderr?: string };
      exitCode = typeof e.code === 'number' ? e.code : 1;
      stdout = typeof e.stdout === 'string' ? e.stdout : '';
      if (exitCode === 3 && MISSING_KEY_MESSAGES[kind]) {
        return res.status(503).json({
          ok: false,
          kind,
          missingCredentials: true,
          items: [],
          error: MISSING_KEY_MESSAGES[kind],
        });
      }
      if (kind === 'lastfm' && exitCode !== 2) {
        return res.status(502).json({
          ok: false,
          kind,
          items: [],
          error: 'O Last.fm não retornou sugestões. Confira o artista e a conexão.',
        });
      }
      if (exitCode !== 2 || !stdout) {
        return res.status(502).json({
          ok: false,
          kind,
          error: (typeof e.stderr === 'string' && e.stderr.trim()) || 'Não foi possível consultar o serviço.',
          items: [],
        });
      }
    }

    try {
      const payload = JSON.parse(stdout) as DiscoverApiPayload;
      if (kind === 'tmdb' && Array.isArray(payload.items)) {
        payload.items = payload.items.map((item) => {
          const posterId = typeof item.poster === 'string' && SAFE_POSTER_RE.test(item.poster)
            ? item.poster
            : '';
          return {
            ...item,
            id: item.id ?? posterId ?? item.title,
            image: posterId ? `/api/discover/poster/${posterId}` : item.image,
          };
        });
      }
      return res.json(payload);
    } catch {
      return res.status(502).json({
        ok: false,
        kind,
        error: 'Resposta inválida do serviço.',
        items: [],
      });
    }
  });
}
