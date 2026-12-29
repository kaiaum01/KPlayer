import test from 'node:test';
import assert from 'node:assert/strict';
import { mergeEpisodes, historyEpisodes, saveEpisode } from '../src/podcastSync.ts';

test('R36S and Web merge only newer positions, preserve finished episodes and reject unsafe input', t => {
  const storage = new Map();
  const original = Object.getOwnPropertyDescriptor(globalThis, 'localStorage');
  Object.defineProperty(globalThis, 'localStorage', {
    configurable: true,
    value: {getItem: k => storage.get(k), setItem: (k, v) => storage.set(k, v)}
  });
  t.after(() => {
    if (original) Object.defineProperty(globalThis, 'localStorage', original);
    else delete globalThis.localStorage;
  });
  const ep = {title:'Teste', url:'https://example.org/test.mp3?a=1&b=2', ms:12000, updated:100};
  assert.equal(mergeEpisodes([ep]), 1);
  assert.equal(mergeEpisodes([{...ep, updated:99, ms:20000}]), 0);
  assert.deepEqual(historyEpisodes(), [ep]);
  assert.throws(() => mergeEpisodes([{...ep, url:'file:///test'}]));
  assert.throws(() => mergeEpisodes([{...ep, ms:-2}]));
  const proxy = '/api/stream?url=' + encodeURIComponent(ep.url);
  saveEpisode(proxy, ep.title, 23456, true);
  assert.equal(historyEpisodes()[0].ms, 23456);
  saveEpisode(proxy, ep.title, -1, true);
  assert.equal(historyEpisodes()[0].ms, -1);
  assert.equal(historyEpisodes().length, 1);
});
