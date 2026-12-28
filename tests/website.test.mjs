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
  const starts = [8.234, 14.115, 21.178, 30.59, 39.996, 55.91, 60.616, 67.674, 73.556, 79.439];
  assert.deepEqual(chapters.map(([, time]) => Number(time)), starts);
  let last = 0;
  for (const [, time, url] of chapters) {
    assert.ok(Number(time) > last && Number(time) < 99);
    assert.equal(url, 'launch/first-frame.mp4#t=' + time);
    last = Number(time);
  }
});

test('the first photograph, play link, scrubber and chapter images match the film', () => {
  const opening = html.match(/data-cell="0">\s*<img[^>]*src="([^"]+)"/)[1];
  assert.equal(opening, 'launch/hero.webp');
  assert.equal(html.match(/<video[^>]*poster="([^"]+)"/)[1], opening);
  assert.match(html, /<video muted playsinline preload="none"/);
  assert.match(html, /class="watch" data-time="0" href="launch\/first-frame\.mp4"/);
  assert.match(html, /id="scrub"[^>]*max="99"/);
  assert.match(html, /<time datetime="PT1M39S">01:39<\/time>/);
  const frames = [...html.matchAll(/data-cell="(-?\d+)"/g)];
  assert.deepEqual(frames.map(([, n]) => Number(n)), [-4,-3,-2,-1,0,1,2,3,4]);
  const cuts = [...html.matchAll(/src="launch\/cut-(\d+)\.webp"/g)];
  assert.deepEqual(cuts.map(([, n]) => Number(n)), [1,2,3,4,5,6,7,8,9,10]);
  const previews = [...html.matchAll(/data-preview="launch\/skim-(\d+)\.webp"/g)];
  assert.deepEqual(previews.map(([, n]) => n), cuts.map(([, n]) => n));
  assert.doesNotMatch(html, /src="launch\/skim-/);
});

// Apply the reel's CSS operations right to left. The video rotates around
// its center, while the negative and each cell use transform-origin: 0 0.
function screenPoint(transform, x, y, width = 0, height = 0) {
  x -= width / 2;
  y -= height / 2;
  const ops = [...transform.matchAll(/(\w+)\(([^)]+)\)/g)];
  for (const [, name, args] of ops.reverse()) {
    const values = args.split(',').map((v, i) => parseFloat(v) *
      (v.trim().endsWith('%') ? (i ? height : width) / 100 : 1));
    const [a, b] = values;
    if (name === 'translate' || name === 'translate3d') {
      x += a;
      y += b;
    } else if (name === 'rotate') {
      const radians = a * Math.PI / 180;
      const c = Math.cos(radians), s = Math.sin(radians);
      [x, y] = [c*x - s*y, s*x + c*y];
    } else if (name === 'scale') {
      x *= a;
      y *= b ?? a;
    } else if (name === 'matrix3d') {
      const m = values;
      const w = m[3]*x + m[7]*y + m[15];
      [x, y] = [(m[0]*x + m[4]*y + m[12])/w, (m[1]*x + m[5]*y + m[13])/w];
    } else assert.fail('Unsupported transform ' + name);
  }
  return [x + width / 2, y + height / 2];
}

test('poster and video stay aligned through scrolling and resizing', () => {
  const window = {};
  let paint;
  const source = readFileSync(new URL('../website/reel.js', import.meta.url), 'utf8');
  runInNewContext(source, {
    window, document: {}, performance: {now: () => 0},
    requestAnimationFrame(callback) { paint = callback; return 1; }
  });
  const children = Array.from({length: 9}, (_, i) => ({dataset: {cell: i - 4}, style: {}}));
  const roll = {children, style: {}};
  const video = {style: {}};
  const reel = window.createReel({
    querySelector: selector => selector === '.negative' ? roll : {style: {}},
    style: {setProperty() {}}, classList: {add() {}}, addEventListener() {}
  }, video);

  let now = 1500;
  for (const [w, h, controls] of [[1440, 900, 0], [390, 844, 0], [844, 390, 44],
    [1280, 677, 58], [960, 540, 65], [920, 812, 58], [740, 360, 44]]) {
    reel.resize(w, h, controls);
    const width = parseFloat(video.style.width), height = width * 9 / 16;
    for (const progress of [0, .15, .5, .85, .96, .35]) {
      paint = undefined;
      reel.move(progress, true, false);
      assert.equal(typeof paint, 'function', 'scroll should schedule a repaint');
      paint(now += 16);
      // The 960 x 540 photograph sits inside 12px side rails and 46px perforations.
      for (const [u, v] of [[.5, .5], [0, 0], [1, 1]]) {
        const cell = screenPoint(children[4].style.transform, 12 + u*960, 46 + v*540);
        const [x, y] = screenPoint(roll.style.transform, ...cell);
        const [vx, vy] = screenPoint(video.style.transform, u*width, v*height, width, height);
        const drift = Math.hypot(vx - x, vy - y);
        assert.ok(drift < .01, `${w}x${h} scroll ${progress} point (${u}, ${v}) drift ${drift}px`);
      }
    }
    reel.move(1, true, false);
    paint(now += 16);
    const [, top] = screenPoint(video.style.transform, 0, 0, width, height);
    const [, bottom] = screenPoint(video.style.transform, width, height, width, height);
    assert.ok(top >= -.01 && bottom <= h - controls + .01, 'allow room below captions');
    assert.ok(Math.abs(width - Math.min(w, (h - controls) * 16 / 9)) < .01, 'maximize the picture');
  }
});

// Simulate the Pages asset binding with real streams split across uneven reads.
const {default: filmWorker} = await import('../website/_worker.js');
const routing = JSON.parse(readFileSync(new URL('../website/_routes.json', import.meta.url)));
const movie = 'https://bitfly.pages.dev/launch/first-frame.mp4';
const sample = new TextEncoder().encode('0123456789abcdefghij');

async function movieRequest(headers = {}, method = 'GET') {
  const request = new Request(movie, {method, headers});
  const ASSETS = {
    async fetch(input) {
      assert.equal(input.headers.has('Range'), false);
      assert.equal(input.headers.has('If-Range'), false);
      const body = method === 'HEAD' ? null : new ReadableStream({
        start(controller) {
          controller.enqueue(sample.subarray(0, 3));
          controller.enqueue(sample.subarray(3, 12));
          controller.enqueue(sample.subarray(12));
          controller.close();
        }
      });
      return new Response(body, {headers: {'Content-Length':'20', ETag:'"v105"'}});
    }
  };
  return filmWorker.fetch(request, {ASSETS});
}

test('route only the movie through the Pages function', async () => {
  assert.deepEqual(routing.include, [new URL(movie).pathname]);
  assert.equal(routing.version, 1);
  const request = new Request('https://bitfly.pages.dev/reel.js');
  const result = await filmWorker.fetch(request, {ASSETS:{fetch: input => input}});
  assert.equal(request, result);
});

test('stream bounded, open-ended and suffix requests across chunk boundaries', async t => {
  // Node supplies the same stream API but lacks the runtime length wrapper.
  class TestFixedLengthStream extends TransformStream {
    constructor(size) {
      let written = 0;
      super({
        transform(chunk, controller) {
          written += chunk.byteLength;
          controller.enqueue(chunk);
        },
        flush() { assert.equal(written, size); }
      });
    }
  }
  globalThis.FixedLengthStream = TestFixedLengthStream;
  t.after(() => { delete globalThis.FixedLengthStream; });
  for (const [spec, first, last] of [
    ['0-0',0,0], ['1-15',1,15], ['3-11',3,11], ['0-',0,19], ['12-',12,19],
    ['18-24',18,19], ['-5',15,19], ['-100',0,19], ['19-19',19,19]
  ]) {
    const response = await movieRequest({Range: 'bytes=' + spec, 'If-Range':'"v105"'});
    assert.equal(response.status, 206);
    assert.equal(response.headers.get('Content-Range'), 'bytes ' + first + '-' + last + '/20');
    assert.equal(response.headers.get('Content-Length'), String(last - first + 1));
    assert.equal(await response.text(), new TextDecoder().decode(sample.slice(first, last + 1)));
  }
  const source = readFileSync(new URL('../website/_worker.js', import.meta.url), 'utf8');
  const staged = source.replace('const deployedBytes = 0;', 'const deployedBytes = 20;');
  const {default: deployed} = await import('data:text/javascript;base64,' + Buffer.from(staged).toString('base64'));
  const request = new Request(movie, {headers: {Range:'bytes=8-11'}});
  const response = await deployed.fetch(request, {ASSETS: {fetch: () => new Response(sample)}});
  assert.equal(response.status, 206);
  assert.equal(response.headers.get('Content-Range'), 'bytes 8-11/20');
  assert.equal(await response.text(), '89ab');
});

test('unavailable ranges get 416 and stale validators fall back to the full movie', async () => {
  for (const Range of ['bytes=20-', 'bytes=5-2', 'bytes=-0']) {
    const r = await movieRequest({Range});
    assert.equal(r.status, 416);
    assert.equal(r.headers.get('Content-Range'), 'bytes */20');
  }
  for (const headers of [{}, {Range:'other=2-5'}, {Range:'bytes=0-1,5-7'}, {Range:'bytes=2-', 'If-Range':'"old"'}]) {
    const r = await movieRequest(headers);
    assert.equal(r.status, 200);
    assert.equal(r.headers.get('Accept-Ranges'), 'bytes');
    assert.equal(await r.text(), new TextDecoder().decode(sample));
  }
  const head = await movieRequest({Range:'bytes=2-5'}, 'HEAD');
  assert.equal(head.status, 200);
  assert.equal(head.headers.get('Content-Length'), '20');
  assert.equal(await head.text(), '');
});
