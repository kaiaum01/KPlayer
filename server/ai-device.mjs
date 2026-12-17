import { aiChat, aiSearch } from './ai-search.mjs';

import { DurableObject } from 'cloudflare:workers';

export class TrialQuota extends DurableObject {
  take() {
    const sql = this.ctx.storage.sql;
    sql.exec('CREATE TABLE IF NOT EXISTS quota(id INTEGER PRIMARY KEY, day TEXT, used INTEGER)');
    const day = new Date().toISOString().slice(0,10);
    return sql.exec(`INSERT INTO quota VALUES(1, ?, 1) ON CONFLICT(id) DO UPDATE SET
      day=excluded.day, used=CASE WHEN day=excluded.day THEN used+1 ELSE 1 END
      WHERE day<>excluded.day OR used<200 RETURNING used`, day).toArray().length === 1;
  }
}

const reply = (status, data = {}) => Response.json(data, { status, headers: { 'Cache-Control': 'no-store' } });
export default {
  async fetch(request, env) {
    const { pathname, search } = new URL(request.url);
    if (request.method !== 'POST' || search || !['/ai/trial', '/ai/chat', '/ai/search', '/ai/pair'].includes(pathname))
      return reply(404);
    const trial = pathname === '/ai/trial';
    if (trial && (!env.AI || !env.QUOTA || !env.AI_LIMIT)) return reply(503);
    if (!trial) {
      if (!env.DEVICE_CODE || !env.NVIDIA_API_KEY || !env.AI_LIMIT) return reply(503);
      const auth = request.headers.get('Authorization') || '';
      const encoder = new TextEncoder();
      const expected = encoder.encode('Bearer ' + env.DEVICE_CODE);
      const received = encoder.encode(auth);
      if (received.length !== expected.length || !crypto.subtle.timingSafeEqual(received, expected))
        return reply(401);
      if (pathname === '/ai/pair') return reply(200, { paired: true });
      if (pathname === '/ai/search') return aiSearch(request, env);
    }
    if (!(await env.AI_LIMIT.limit({ key: request.headers.get('CF-Connecting-IP') || 'unknown' })).success)
      return reply(429);
    if (request.headers.get('content-type') !== 'application/json' ||
        !(Number(request.headers.get('content-length')) > 0 && Number(request.headers.get('content-length')) <= 65536))
      return reply(400);
    const data = await request.json().catch(() => null);
    const controller = new AbortController();
    const timer = setTimeout(() => controller.abort(), 45000);
    try {
      const result = await aiChat(data?.messages, env.NVIDIA_API_KEY, controller.signal, trial ? env : null, data?.sources);
      return reply(result.status, result);
    } catch {
      return reply(502);
    } finally {
      clearTimeout(timer);
    }
  }
};
