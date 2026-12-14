import test from 'node:test';
import assert from 'node:assert/strict';
import worker from '../server/youtube-device.mjs';

const env = { GOOGLE_YOUTUBE_CLIENT_ID: 'test-id', GOOGLE_YOUTUBE_CLIENT_SECRET: 'test-secret' };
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
    calls.push([url, Object.fromEntries(init.body)]);
    assert.equal(init.redirect, 'error');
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
