import test from 'node:test';
import assert from 'node:assert/strict';
import worker from '../server/youtube-device.mjs';
import { aiSearch } from '../server/ai-search.mjs';

const env = { GOOGLE_YOUTUBE_CLIENT_ID: 'test-id', GOOGLE_YOUTUBE_CLIENT_SECRET: 'test-secret' };
test('AI search forwards no Google data and rejects malformed replies', async t => {
  const ask = bindings => aiSearch(new Request('https://test.invalid/ai/search', {
    method: 'POST', body: 'q=relaxar&kind=music',
    headers: { 'Content-Type': 'application/x-www-form-urlencoded;charset=UTF-8',
      'Content-Length': '20', 'Authorization': 'Bearer private-google' }
  }), bindings);
  const bindings = { ...env, NVIDIA_API_KEY: 'mock', AI_LIMIT: { limit: async () => ({ success: true }) } };
  let content = 'lofi jazz';
  const upstream = t.mock.method(globalThis, 'fetch', async (url, init) => {
    assert.equal(url, 'https://integrate.api.nvidia.com/v1/chat/completions');
    assert.equal(init.headers.Authorization, 'Bearer mock');
    assert.equal(JSON.parse(init.body).messages[1].content, 'relaxar');
    assert.doesNotMatch(init.body, /private-google|test-secret/);
    return Response.json({ choices: [{ message: { content } }] });
  });
  assert.equal((await ask(env)).status, 503);
  assert.equal((await ask({ ...bindings, AI_LIMIT: { limit: async () => ({ success: false }) } })).status, 429);
  assert.equal(upstream.mock.callCount(), 0);
  assert.deepEqual(await (await ask(bindings)).json(), { query: 'lofi jazz' });
  content = 'https://example.com';
  assert.equal((await ask(bindings)).status, 502);
});
function post(path, form) {
  const body = new URLSearchParams(form).toString();
  return worker.fetch(new Request('https://test.invalid/' + path, {
    method: 'POST', body, headers: {
      'Content-Type': 'application/x-www-form-urlencoded', 'Content-Length': String(body.length)
    }
  }), env);
}

test('only the TV read-only scope and fixed Google endpoints are used', async t => {
  const calls = [];
  t.mock.method(globalThis, 'fetch', (url, init) => {
    calls.push([url, Object.fromEntries(new URLSearchParams(init.body))]);
    assert.equal(init.redirect, 'manual');
    return Response.json({ device_code: 'code', client_secret: 'private' });
  });
  const result = await post('device/code', { scope: 'other', client_id: 'foreign' });
  assert.deepEqual(await result.json(), { device_code: 'code' });
  assert.equal(result.headers.get('cache-control'), 'no-store');
  assert.deepEqual(calls[0], ['https://oauth2.googleapis.com/device/code', {
    client_id: 'test-id', scope: 'https://www.googleapis.com/auth/youtube.readonly'
  }]);
  for (const grant of [{ grant_type: 'refresh_token', refresh_token: 'r' },
      { grant_type: 'urn:ietf:params:oauth:grant-type:device_code', device_code: 'd' }]) {
    await post('token', { ...grant, client_secret: 'foreign', redirect_uri: 'https://example.org' });
    assert.deepEqual(calls.at(-1), ['https://oauth2.googleapis.com/token', {
      client_id: 'test-id', client_secret: 'test-secret', ...grant
    }]);
  }
  assert.equal((await post('token', { grant_type: 'authorization_code' })).status, 400);
  assert.equal((await post('token?foo', { grant_type: 'refresh_token' })).status, 400);
  assert.equal(calls.length, 3);
});

test('throttled consoles receive slow_down without contacting Google', async t => {
  const upstream = t.mock.method(globalThis, 'fetch', () => { throw Error('Unexpected request'); });
  const request = new Request('https://test.invalid/token', {
    method: 'POST', headers: { 'CF-Connecting-IP': '192.0.2.1' }
  });
  const result = await worker.fetch(request, { ...env, LOGIN_LIMIT: {
    async limit({ key }) {
      assert.equal(key, '192.0.2.1');
      return { success: false };
    }
  } });
  assert.deepEqual(await result.json(), { error: 'slow_down' });
  assert.equal(upstream.mock.callCount(), 0);
});
