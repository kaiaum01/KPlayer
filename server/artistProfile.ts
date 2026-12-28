import type { Express, Request, Response } from 'express';
import { execFile } from 'node:child_process';
import { createHash } from 'node:crypto';
import fs from 'node:fs/promises';
import path from 'node:path';
import { promisify } from 'node:util';

const execFileAsync = promisify(execFile);

const SAFE_KEY_RE = /^[0-9a-f]{24}$/;

export interface ArtistAlbumItem {
  name: string;
  year: string;
  thumb?: string;
}

export interface ArtistProfilePayload {
  ok: boolean;
  key: string;
  source: 'cache' | 'online';
  offlineFallback?: boolean;
  name: string;
  genre: string;
  style: string;
  formedYear: string;
  country: string;
  bio: string;
  bioLang: string;
  imageUrl: string | null;
  albums: ArtistAlbumItem[];
  cachedAt: number;
}

function foldArtistName(value: string): string {
  return value
    .normalize('NFKD')
    .replace(/[\u0300-\u036f]/g, '')
    .toLowerCase()
    .trim()
    .replace(/\s+/g, ' ');
}

function artistKey(name: string): string {
  return createHash('sha256').update(foldArtistName(name), 'utf8').digest('hex').slice(0, 24);
}

function detectImageMime(buf: Buffer): string | null {
  if (buf.length >= 3 && buf[0] === 0xff && buf[1] === 0xd8 && buf[2] === 0xff) {
    return 'image/jpeg';
  }
  if (
    buf.length >= 8 &&
    buf[0] === 0x89 &&
    buf[1] === 0x50 &&
    buf[2] === 0x4e &&
    buf[3] === 0x47
  ) {
    return 'image/png';
  }
  return null;
}

export function registerArtistProfileRoutes(app: Express, rootDir: string): void {
  const runtimeDir = path.join(rootDir, 'ports', 'kplayer');
  const scriptPath = path.join(runtimeDir, 'media_online.py');
  const cacheDir = path.join(runtimeDir, 'midias', '.artists');

  app.get('/api/music/artist', async (req: Request, res: Response) => {
    const rawName = String(req.query.name ?? '').trim();
    const refresh = req.query.refresh === '1' || req.query.refresh === 'true' ? '1' : '0';
    if (!rawName || rawName.length > 120) {
      return res.status(400).json({ ok: false, error: 'Informe um nome de artista válido.' });
    }

    const key = artistKey(rawName);
    if (!SAFE_KEY_RE.test(key)) {
      return res.status(400).json({ ok: false, error: 'Chave de artista inválida.' });
    }

    let exitCode = 0;
    let stderrMsg = '';
    try {
      await execFileAsync('python3', [scriptPath, 'artist', rawName, refresh], {
        cwd: runtimeDir,
        timeout: 20_000,
        maxBuffer: 2 * 1024 * 1024,
      });
    } catch (err: unknown) {
      const e = err as { code?: number | string; stderr?: string };
      exitCode = typeof e.code === 'number' ? e.code : 1;
      stderrMsg = typeof e.stderr === 'string' ? e.stderr.trim() : '';
    }

    if (exitCode !== 0 && exitCode !== 2) {
      return res.status(404).json({
        ok: false,
        error: stderrMsg || 'Artista não encontrado no TheAudioDB.',
      });
    }

    const jsonPath = path.join(cacheDir, `${key}.json`);
    const imgPath = path.join(cacheDir, `${key}.img`);
    try {
      const rawJson = await fs.readFile(jsonPath, 'utf8');
      const parsed = JSON.parse(rawJson) as Record<string, unknown>;
      let hasImage = false;
      try {
        await fs.access(imgPath);
        hasImage = true;
      } catch {
        hasImage = false;
      }
      const albumsRaw = Array.isArray(parsed.albums) ? parsed.albums : [];
      const albums: ArtistAlbumItem[] = albumsRaw
        .filter((a): a is Record<string, unknown> => Boolean(a && typeof a === 'object'))
        .map((a) => ({
          name: String(a.name ?? '').slice(0, 140),
          year: String(a.year ?? '').slice(0, 8),
        }))
        .filter((a) => a.name.length > 0)
        .slice(0, 16);

      const source: 'cache' | 'online' =
        exitCode === 2 ? 'cache' : refresh === '1' ? 'online' : 'cache';

      const payload: ArtistProfilePayload = {
        ok: true,
        key,
        source,
        offlineFallback: exitCode === 2,
        name: String(parsed.name ?? rawName),
        genre: String(parsed.genre ?? ''),
        style: String(parsed.style ?? ''),
        formedYear: String(parsed.formedYear ?? parsed.year ?? ''),
        country: String(parsed.country ?? ''),
        bio: String(parsed.bio ?? ''),
        bioLang: String(parsed.bioLang ?? parsed.bio_lang ?? ''),
        imageUrl: hasImage ? `/api/music/artist/image?key=${key}` : null,
        albums,
        cachedAt: Number(parsed.cachedAt ?? 0),
      };
      return res.json(payload);
    } catch {
      return res.status(404).json({
        ok: false,
        error: stderrMsg || 'Não foi possível ler o cache do artista.',
      });
    }
  });

  app.get('/api/music/artist/image', async (req: Request, res: Response) => {
    const key = String(req.query.key ?? '').trim();
    if (!SAFE_KEY_RE.test(key)) {
      return res.status(400).end();
    }
    try {
      const realCache = await fs.realpath(cacheDir);
      const target = path.join(realCache, `${key}.img`);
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
}
