import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { test } from 'node:test';
import { runInNewContext } from 'node:vm';

const html = readFileSync(new URL('../website/index.html', import.meta.url), 'utf8');
const script = readFileSync(new URL('../website/releases.js', import.meta.url), 'utf8');
const base = 'https://github.com/aryan-astra/BitFly-torrent-stream/releases/';
const version = html.match(/data-version>v([\d.]+)</)[1];

function files(v) {
  const out = {};
  for (const arch of ['x64', 'arm64']) {
    const stem = base + 'download/v' + v + '/';
    out[arch + '-setup'] = stem + 'BitFly.Desktop-win-' + arch + '-Setup.exe';
    out[arch + '-zip'] = stem + 'BitFly-' + v + '-windows-' + arch + '.zip';
    out[arch + '-hash'] = stem + 'BitFly-' + v + '-windows-' + arch + '-SHA256SUMS.txt';
  }
  return out;
}

function release(v) {
  return {
    tag_name: 'v' + v, draft: false, prerelease: false,
    assets: Object.values(files(v)).map(url => ({
      name: url.split('/').pop(), browser_download_url: url, size: 100
    }))
  };
}

async function simulate(latest, count = 14) {
  const links = [...html.matchAll(/<a data-asset="([^"]+)"[^>]+href="([^"]+)"/g)]
    .map(([, asset, href]) => ({dataset: {asset}, href}));
  const label = {textContent: 'v' + version};
  const notes = {href: html.match(/class="version" href="([^"]+)"/)[1]};
  const stars = {hidden: true};
  const document = {
    querySelector: selector => ({'[data-version]': label, '.version': notes, '#stars': stars})[selector],
    querySelectorAll: selector => ({'[data-asset]': links, '[data-version]': [label]})[selector]
  };
  const fetch = async url => {
    if (latest instanceof Error) throw latest;
    return {ok: !!latest, json: async () => url.endsWith('/latest') ? latest : {stargazers_count: count}};
  };
  runInNewContext(script, {document, fetch, setTimeout, clearTimeout, AbortController});
  await new Promise(resolve => setImmediate(resolve));
  return {links, label, notes, stars};
}

function checkLinks({links, label, notes}, v) {
  const expected = files(v);
  assert.equal(label.textContent, 'v' + v);
  assert.equal(notes.href, base + 'tag/v' + v);
  assert.deepEqual(new Set(links.map(l => l.dataset.asset)), new Set(Object.keys(expected)));
  for (const l of links) assert.equal(l.href, expected[l.dataset.asset]);
}

test('offline, blocked, and rate-limited visitors get a complete, pinned set', async () => {
  for (const failure of [null, new Error('offline')]) {
    const page = await simulate(failure);
    checkLinks(page, version);
    assert.equal(page.stars.hidden, true);
  }
});

test('adopt all assets atomically for a newer stable release', async () => {
  const page = await simulate(release('10.10.12'), 0);
  checkLinks(page, '10.10.12');
  assert.equal(page.stars.hidden, false);
  assert.equal(page.stars.textContent, '0');
});

test('reject partial, older, draft, prerelease, malformed or redirected assets', async () => {
  const next = release('10.10.12');
  for (const invalid of [
    release('0.1.1'), {...next, draft: true}, {...next, prerelease: true},
    {...next, tag_name: 'v..'}, {...next, assets: next.assets.slice(1)},
    {...next, assets: [...next.assets.slice(0,-1), {...next.assets.at(-1), size: 0}]},
    {...next, assets: [{...next.assets[0], browser_download_url: 'https://example.org/download'}, ...next.assets.slice(1)]}
  ]) checkLinks(await simulate(invalid), version);
});

test('every chapter works as a direct link without scripting', () => {
  const chapters = [...html.matchAll(/class="shot" data-time="([\d.]+)" href="([^"]+)"/g)];
  assert.equal(chapters.length, 9);
  let last = 0;
  for (const [, time, url] of chapters) {
    assert.ok(Number(time) > last && Number(time) < 123.6);
    assert.equal(url, 'launch/bitfly-1.0.5.mp4#t=' + time);
    last = Number(time);
  }
});
