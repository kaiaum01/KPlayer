import type { Express, Request, Response } from 'express';
import { execFile } from 'node:child_process';
import fs from 'node:fs/promises';
import path from 'node:path';
import { promisify } from 'node:util';

const execFileAsync = promisify(execFile);

const IMAGE_MIME: Record<string, string> = {
  '.png': 'image/png',
  '.jpg': 'image/jpeg',
  '.jpeg': 'image/jpeg',
  '.webp': 'image/webp',
  '.gif': 'image/gif',
};

const SAFE_PORT_ID_RE = /^[A-Za-z0-9._() -]{1,120}$/;

export interface PortEntryPayload {
  id: string;
  name: string;
  desc: string;
  developer: string;
  genre: string;
  shName: string;
  shPath: string;
  shExists: boolean;
  folderName: string;
  folderPath: string;
  folderExists: boolean;
  imageRel: string;
  imagePath: string;
  imageExists: boolean;
  inGamelist: boolean;
  gamelistPath: string;
  protected: boolean;
  sizeBytes: number;
  filesCount: number;
  status: string;
  issues: string[];
}

export interface PortsScanPayload {
  ok: boolean;
  portsDir: string;
  gamelistFound: boolean;
  totalPorts: number;
  totalBytes: number;
  ports: PortEntryPayload[];
}

async function runPortsWorker(rootDir: string, args: string[]): Promise<{ stdout: string; code: number }> {
  const script = path.join(rootDir, 'ports', 'kplayer', 'ports_manager.py');
  try {
    const { stdout } = await execFileAsync('python3', [script, ...args], {
      cwd: rootDir,
      timeout: 25_000,
      maxBuffer: 4 * 1024 * 1024,
    });
    return { stdout, code: 0 };
  } catch (err: unknown) {
    const e = err as { stdout?: string; code?: number | string };
    return {
      stdout: typeof e.stdout === 'string' ? e.stdout : '',
      code: typeof e.code === 'number' ? e.code : 1,
    };
  }
}

export function registerPortsRoutes(app: Express, rootDir: string): void {
  const listPorts = async (): Promise<PortsScanPayload> => {
    const { stdout } = await runPortsWorker(rootDir, ['list', '--json']);
    const parsed = JSON.parse(stdout) as PortsScanPayload;
    return parsed;
  };

  app.get('/api/ports/list', async (_req: Request, res: Response) => {
    try {
      const data = await listPorts();
      const ports = (data.ports || []).map((p) => ({
        id: p.id,
        name: p.name,
        desc: p.desc,
        developer: p.developer,
        genre: p.genre,
        shName: p.shName,
        shExists: p.shExists,
        folderName: p.folderName,
        folderExists: p.folderExists,
        imageExists: p.imageExists,
        imageUrl: p.imageExists ? `/api/ports/image?id=${encodeURIComponent(p.id)}` : '',
        inGamelist: p.inGamelist,
        protected: p.protected,
        sizeBytes: p.sizeBytes,
        filesCount: p.filesCount,
        status: p.status,
        issues: p.issues,
      }));
      return res.json({
        ok: true,
        portsDir: data.portsDir,
        gamelistFound: data.gamelistFound,
        totalPorts: ports.length,
        totalBytes: data.totalBytes,
        ports,
      });
    } catch {
      return res.status(500).json({ ok: false, error: 'Não foi possível ler a pasta ports.' });
    }
  });

  app.get('/api/ports/image', async (req: Request, res: Response) => {
    const id = String(req.query.id ?? '').trim();
    if (!SAFE_PORT_ID_RE.test(id)) {
      return res.status(400).end();
    }
    try {
      const data = await listPorts();
      const target = (data.ports || []).find((p) => p.id === id);
      if (!target || !target.imageExists || !target.imagePath || !data.portsDir) {
        return res.status(404).end();
      }
      const rootReal = await fs.realpath(data.portsDir);
      const imgReal = await fs.realpath(target.imagePath);
      const rel = path.relative(rootReal, imgReal);
      if (!rel || rel.startsWith('..') || path.isAbsolute(rel)) {
        return res.status(403).end();
      }
      const ext = path.extname(imgReal).toLowerCase();
      const mime = IMAGE_MIME[ext];
      if (!mime) {
        return res.status(403).end();
      }
      const buf = await fs.readFile(imgReal);
      res.setHeader('Content-Type', mime);
      res.setHeader('Cache-Control', 'private, max-age=30');
      return res.send(buf);
    } catch {
      return res.status(404).end();
    }
  });

  app.post('/api/ports/uninstall', async (req: Request, res: Response) => {
    const id = String((req.body as { id?: unknown } | undefined)?.id ?? '').trim();
    if (!SAFE_PORT_ID_RE.test(id)) {
      return res.status(400).json({ ok: false, error: 'Identificador de port inválido.' });
    }
    try {
      const { stdout, code } = await runPortsWorker(rootDir, ['uninstall', '--id', id]);
      const parsed = stdout ? (JSON.parse(stdout) as Record<string, unknown>) : { ok: false };
      if (code === 3) {
        return res.status(403).json(parsed);
      }
      return res.status(code === 0 ? 200 : 400).json(parsed);
    } catch {
      return res.status(500).json({ ok: false, error: 'Falha ao desinstalar o port.' });
    }
  });
}
