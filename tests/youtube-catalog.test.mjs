// node --import tsx --test tests/youtube-catalog.test.mjs
import test from 'node:test';
import assert from 'node:assert/strict';
import { registerYouTubeRoutes } from '../server/youtubeMusic.ts';

test('concurrent public searches share one request and recover after failure', async t => {
  const previous = process.env.YOUTUBE_API_KEY;
  delete process.env.YOUTUBE_API_KEY;
  t.after(() => {
    if (previous === undefined) delete process.env.YOUTUBE_API_KEY;
    else process.env.YOUTUBE_API_KEY = previous;
  });
  const routes = new Map();
  registerYouTubeRoutes({ get: (path, fn) => routes.set(path, fn), post() {} });
  const search = () => routes.get('/api/youtube/search')(
    { query: { q: 'demo', mode: 'video' }, headers: {}, get() {} },
    { status() { return this; }, json(body) { return body; } }
  );
  const videoRenderer = { videoId: 'Abcdefg-123', title: { simpleText: 'Demo' } };
  const sectionListRenderer = { contents: [{ itemSectionRenderer: { contents: [{ videoRenderer }] } }] };
  const data = { contents: { twoColumnSearchResultsRenderer: { primaryContents: { sectionListRenderer } } } };
  let calls = 0;
  t.mock.method(globalThis, 'fetch', async () => {
    if (++calls === 1) throw new Error('offline');
    return new Response('var ytInitialData = ' + JSON.stringify(data) + ';</script>');
  });
  assert.equal((await search()).ok, false);
  const [a, b] = await Promise.all([search(), search()]);
  assert.equal(a.tracks[0].id, videoRenderer.videoId);
  assert.deepEqual(a, b);
  assert.equal(calls, 2);
  assert.deepEqual(await search(), a);
  assert.equal(calls, 2);
});
