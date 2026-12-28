// Only the launch film needs a function. Pages serves the rest directly.
const moviePath = '/launch/bitfly-1.0.5.mp4';
// The ASSETS binding can omit the size that the public response eventually
// receives. The staging script fills this in from the exact file it uploads.
const deployedBytes = 0;

function byteRange(value, size) {
  // Unsupported units and multipart requests fall back to a full response.
  const match = /^bytes=(\d*)-(\d*)$/i.exec(value.trim());
  if (!match || (!match[1] && !match[2])) return null;
  const [, from, to] = match;
  const start = from ? Number(from) : Math.max(0, size - Number(to));
  const end = from && to ? Math.min(size - 1, Number(to)) : size - 1;
  return start >= size || start > end ? {invalid: true} : {start, end};
}

async function copyBytes(body, writable, start, end) {
  const reader = body.getReader();
  const writer = writable.getWriter();
  let offset = 0;
  try {
    while (offset <= end) {
      const {value, done} = await reader.read();
      if (done) throw new Error('Unexpected end of the launch film');
      const next = offset + value.byteLength;
      if (next > start) {
        await writer.write(value.subarray(Math.max(0, start - offset), end + 1 - offset));
      }
      offset = next;
    }
    await writer.close();
  } catch (error) {
    await writer.abort(error).catch(() => {});
  } finally {
    await reader.cancel().catch(() => {});
    writer.releaseLock();
    reader.releaseLock();
  }
}

export default {
  async fetch(request, env) {
    if (new URL(request.url).pathname !== moviePath || !['GET','HEAD'].includes(request.method))
      return env.ASSETS.fetch(request);

    const spec = request.headers.get('Range');
    const validator = request.headers.get('If-Range');
    const headers = new Headers(request.headers);
    headers.delete('Range');
    headers.delete('If-Range');
    headers.set('Accept-Encoding', 'identity');
    const source = await env.ASSETS.fetch(new Request(request, {headers}));
    if (source.status !== 200) return source;
    const out = new Headers(source.headers);
    out.set('Accept-Ranges', 'bytes');
    out.set('Content-Type', 'video/mp4');
    out.set('X-Content-Type-Options', 'nosniff');
    out.set('Referrer-Policy', 'no-referrer');
    out.set('Cache-Control', 'public, max-age=86400, no-transform');
    const full = () => new Response(source.body, {headers: out});
    if (!spec || request.method === 'HEAD' ||
        (validator && validator !== out.get('ETag') && validator !== out.get('Last-Modified')))
      return full();

    const size = Number(out.get('Content-Length')) || deployedBytes;
    if (!Number.isSafeInteger(size) || size <= 0 || !source.body) return full();
    const range = byteRange(spec, size);
    if (!range) return full();
    if (range.invalid) {
      await source.body.cancel();
      out.set('Content-Range', 'bytes */' + size);
      out.set('Content-Length', '0');
      return new Response(null, {status: 416, headers: out});
    }
    const {start, end} = range;
    const length = end - start + 1;
    out.set('Content-Range', 'bytes ' + start + '-' + end + '/' + size);
    out.set('Content-Length', String(length));
    if (length === size) return new Response(source.body, {status: 206, headers: out});

    // FixedLengthStream preserves the 206 length without holding an entire
    // 1080p movie per viewer in memory. Backpressure follows the viewer.
    const {readable, writable} = new FixedLengthStream(length);
    void copyBytes(source.body, writable, start, end);
    return new Response(readable, {status: 206, headers: out});
  }
};
