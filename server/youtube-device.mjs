// Stateless Cloudflare Worker. Configure both OAuth values as Worker secrets.
// Never log request bodies or upstream replies.
const google = 'https://oauth2.googleapis.com/';
const deviceGrant = 'urn:ietf:params:oauth:grant-type:device_code';
const valid = value => typeof value === 'string' && /^[!-~]{1,4096}$/.test(value);
const reply = (data, status = 200) => Response.json(data, {
  status, headers: { 'Cache-Control': 'no-store' }
});

export default {
  async fetch(request, env) {
    const { pathname, search } = new URL(request.url);
    if (request.method !== 'POST' || search || !['/device/code', '/token'].includes(pathname))
      return reply({ error: 'invalid_request' }, 400);
    if (env.LOGIN_LIMIT) {
      const { success } = await env.LOGIN_LIMIT.limit({ key: request.headers.get('CF-Connecting-IP') || 'unknown' });
      if (!success) return reply({ error: 'slow_down' });
    }
    const { GOOGLE_YOUTUBE_CLIENT_ID: client_id, GOOGLE_YOUTUBE_CLIENT_SECRET: client_secret } = env;
    if (!client_id || !client_secret) return reply({ error: 'unavailable' }, 503);
    const length = Number(request.headers.get('content-length'));
    const mediaType = (request.headers.get('content-type') || '').toLowerCase().split(';')[0].trim();
    if (!Number.isFinite(length) || length <= 0 || length > 16384 || mediaType !== 'application/x-www-form-urlencoded')
      return reply({ error: 'invalid_request' }, 400);
    const form = new URLSearchParams(await request.text());
    const body = { client_id };
    if (pathname === '/device/code') {
      body.scope = 'https://www.googleapis.com/auth/youtube.readonly';
    } else {
      const grant = form.get('grant_type');
      const key = grant === deviceGrant ? 'device_code' : grant === 'refresh_token' ? 'refresh_token' : null;
      if (!key || !valid(form.get(key))) return reply({ error: 'invalid_request' }, 400);
      Object.assign(body, { client_secret, grant_type: grant, [key]: form.get(key) });
    }
    try {
      const res = await fetch(google + pathname.slice(1), {
        method: 'POST', body: new URLSearchParams(body).toString(), redirect: 'manual',
        headers: { 'Content-Type': 'application/x-www-form-urlencoded', 'Accept': 'application/json',
          'User-Agent': 'KPlayer/3.2.2 (+https://github.com/kaiaum01/KPlayer)' },
        signal: typeof AbortSignal.timeout === 'function' ? AbortSignal.timeout(12000) : undefined
      });
      if (!res.headers.get('content-type')?.includes('application/json'))
        return reply({ error: 'upstream_format', status: res.status }, 502);
      const data = await res.json().catch(() => null);
      if (!data || typeof data !== 'object') return reply({ error: 'unavailable' }, 502);
      if (data.error) return reply({ error: data.error });
      if (!res.ok) return reply({ error: 'unavailable' }, 502);
      const fields = pathname === '/device/code'
        ? ['device_code', 'verification_url', 'verification_uri', 'user_code', 'expires_in', 'interval']
        : ['access_token', 'refresh_token', 'expires_in'];
      return reply(Object.fromEntries(fields.map(k => [k, data[k]])));
    } catch {
      return reply({ error: 'unavailable' }, 502);
    }
  }
};
