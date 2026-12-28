// Every link has a working HTML fallback. Only adopt a complete stable release.
(() => {
  'use strict';
  const repo = 'aryan-astra/BitFly-torrent-stream';
  const origin = 'https://github.com/' + repo + '/releases/download/';
  const fallback = document.querySelector('[data-version]').textContent.substring(1);
  const assetsFor = version => {
    const result = new Map();
    for (const arch of ['x64','arm64']) {
      const base = 'BitFly-' + version + '-windows-' + arch;
      result.set(arch + '-setup', 'BitFly.Desktop-win-' + arch + '-Setup.exe');
      result.set(arch + '-zip', base + '.zip');
      result.set(arch + '-hash', base + '-SHA256SUMS.txt');
    }
    return result;
  };
  const newer = (a,b) => {
    const left = a.split('.').map(Number);
    const right = b.split('.').map(Number);
    for (let i = 0; i < 3; i++) if (left[i] !== right[i]) return left[i] > right[i];
    return true;
  };
  const read = async path => {
    const controller = new AbortController();
    const timeout = setTimeout(() => controller.abort(), 5000);
    try {
      const response = await fetch('https://api.github.com/repos/' + repo + path, {
        credentials: 'omit', referrerPolicy: 'no-referrer', signal: controller.signal
      });
      if (response.ok) return await response.json();
    } catch {
      // Private browsing and offline use should leave the static links intact.
    } finally { clearTimeout(timeout); }
  };
  read('').then(meta => {
    if (!Number.isSafeInteger(meta?.stargazers_count) || meta.stargazers_count < 0) return;
    const count = document.querySelector('#stars');
    count.textContent = new Intl.NumberFormat('en', {notation: 'compact'}).format(meta.stargazers_count);
    count.hidden = false;
  });
  read('/releases/latest').then(release => {
    if (!release || release.draft || release.prerelease || !Array.isArray(release.assets)) return;
    if (!/^v\d{1,6}\.\d{1,6}\.\d{1,6}$/.test(release.tag_name)) return;
    const tag = release.tag_name;
    const version = tag.slice(1);
    if (!newer(version, fallback)) return;
    const expected = assetsFor(version);
    const root = origin + tag + '/';
    for (const name of expected.values()) {
      if (!release.assets.some(a => a?.name === name && a.browser_download_url === root + name && a.size > 0))
        return;
    }
    for (const link of document.querySelectorAll('[data-asset]')) {
      const name = expected.get(link.dataset.asset);
      if (name) link.href = root + name;
    }
    for (const label of document.querySelectorAll('[data-version]')) label.textContent = tag;
    document.querySelector('.version').href = 'https://github.com/' + repo + '/releases/tag/' + tag;
  });
})();
