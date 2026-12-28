import type { Express, Request, Response } from 'express';
import { execFile } from 'node:child_process';
import path from 'node:path';
import { promisify } from 'node:util';

const execFileAsync = promisify(execFile);

const ALLOWED_KINDS = new Set([
  'deezer',
  'lastfm',
  'tvmaze',
  'anilist',
  'openf1',
  'games',
  'wiki',
  'currency',
]);

export interface DiscoverApiItem {
  id: string;
  title: string;
  subtitle: string;
  badge: string;
  desc: string;
  image?: string;
  url?: string;
  previewUrl?: string;
  rate?: number;
  code?: string;
}

export interface DiscoverApiPayload {
  ok: boolean;
  kind: string;
  query: string;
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

  app.get('/api/discover/:kind', async (req: Request, res: Response) => {
    const kind = String(req.params.kind ?? '').trim().toLowerCase();
    if (!ALLOWED_KINDS.has(kind)) {
      return res.status(400).json({ ok: false, error: 'Serviço inválido.' });
    }

    const query = String(req.query.q ?? req.query.query ?? '').trim().slice(0, 120);
    const refresh = req.query.refresh === '1' || req.query.refresh === 'true';
    const args = [scriptPath, kind, '--query', query, '--json'];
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
      if (kind === 'lastfm' && exitCode !== 2) {
        return res.status(exitCode === 3 ? 503 : 502).json({
          ok: false, kind, items: [], error: exitCode === 3
            ? 'Configure LASTFM_API_KEY no servidor para usar o Last.fm.'
            : 'O Last.fm não retornou sugestões. Confira o artista e a conexão.',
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
