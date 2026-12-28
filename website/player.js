/* One video moves from the center of the reel to the full player. */
(() => {
  'use strict';
  const $ = (selector) => document.querySelector(selector);
  const intro = $('#intro');
  const stage = $('.stage');
  const landing = $('.landing');
  const theater = $('#theater');
  const film = $('video');
  const reel = window.createReel?.(stage, film);
  const options = $('#options');
  const reduced = matchMedia('(prefers-reduced-motion: reduce)');
  const saveData = Boolean(navigator.connection?.saveData);
  const clamp = v => Math.max(0, Math.min(1, v));
  const smooth = s => s * s * (3 - 2 * s);
  const icon = (node, name, label) => {
    node.querySelector('use').setAttribute('href', '#' + name);
    node.setAttribute('aria-label', label);
    node.title = label;
  };
  const controls = $('#playback');
  const scrub = $('#scrub');
  const audio = $('#audio');
  const full = $('#fullscreen');
  const exit = $('.exit-film');
  const play = $('.big-play');
  const status = $('.film-error');
  const strip = $('.strip');
  const browse = $('.browse');
  const prev = $('#prev');
  const next = $('#next');
  let width, height, distance, hold;
  let animation = 0, progress = 0, watching = false;
  let manual = false, pauseReason = '', soundChosen = false, timer = 0, seekByHand = false;
  let restoreFocus = false;
  let explicitMute = false;
  const touch = matchMedia('(hover: none)');
  const repaint = () => {
    const delta = -intro.getBoundingClientRect().top;
    progress = clamp(delta / distance);
    const visible = delta < distance + hold + height && delta > -height;
    updateFilm(delta);
    reel.move(progress, visible, reduced.matches);
  };
  const resize = () => {
    if (document.fullscreenElement) return;
    const nextWidth = document.documentElement.clientWidth;
    const nextHeight = document.documentElement.clientHeight;
    // Stay on the same video frame during rotation. A mobile browser's
    // address bar can resize the viewport while the reader scrolls away.
    const keepFilm = watching && !animation &&
      (width !== nextWidth || !touch.matches || Math.abs(nextHeight - height) > 120);
    width = nextWidth;
    height = nextHeight;
    distance = reduced.matches ? height : Math.round(Math.max(300, height * .94));
    hold = Math.round(height * .30);
    for (const [key, value] of Object.entries({stage: height, distance, hold}))
      intro.style.setProperty('--' + key, value + 'px');
    const reserved = width >= height && height < 900 ? $('.controls').offsetHeight : 0;
    reel.resize(width, height, reserved);
    if (keepFilm) scrollTo(0, intro.offsetTop + distance + Math.floor(hold * .28));
    positionMenu();
    updateStrip();
    repaint();
  };
  const listen = () => {
    if (film.error) return;
    status.hidden = true;
    pauseReason = '';
    film.play().catch((error) => {
      if (error.name === 'AbortError' || !film.paused) return;
      pauseReason = 'gesture';
      refreshPlayback();
    });
  };
  function updateFilm(delta) {
    const scene = progress >= (reduced.matches ? .99 : .955) && delta < distance + hold + height * .52;
    if (progress > .2 && !saveData && !reduced.matches && film.preload === 'none')
      film.preload = 'metadata';
    const wasFocused = theater.contains(document.activeElement);
    const faded = progress >= (reduced.matches ? .99 : .40);
    landing.inert = faded;
    theater.inert = !scene;
    if (faded) options.open = false;
    if (restoreFocus && !faded && progress < .025) {
      restoreFocus = false;
      $('.watch').focus({preventScroll: true});
    }
    if (scene !== watching) {
      watching = scene;
      if (watching) {
        if (!manual && !pauseReason && !film.ended && !saveData && !reduced.matches && !document.hidden) {
          film.muted = true;
          soundChosen = explicitMute;
          refreshVolume();
          listen();
        }
        if (manual) {
          manual = false;
          controls.focus({preventScroll: true});
        }
        showControls();
      } else if (!manual) {
        if (!film.paused) film.pause();
        if (wasFocused && delta < distance) restoreFocus = true;
      }
    }
    // The first image is an exact copy of frame zero. Never download the
    // film for visitors who leave the landing page untouched.
    const exposed = (reduced.matches ? progress >= .99 : progress > .10) || manual;
    theater.classList.toggle('exposed', exposed);
    stage.classList.toggle('between', progress > .11 && !scene && progress < .955);
    if (progress < .025 && !manual && !watching) {
      if (film.currentTime > 0 && !film.seeking && !film.error) film.currentTime = 0;
      pauseReason = '';
    }
  }
  function cancelMove() {
    if (!animation) return;
    cancelAnimationFrame(animation);
    animation = 0;
    if (manual && !watching) film.pause();
    manual = false;
    restoreFocus = false;
    repaint();
  }
  function glide(to) {
    const from = window.scrollY;
    if (reduced.matches || Math.abs(to - from) < 3) {
      scrollTo(0, to);
      repaint();
      return;
    }
    const start = performance.now();
    const duration = to > from ? 940 : manual ? 460 : 660;
    const step = now => {
      const p = clamp((now - start) / duration);
      scrollTo(0, from + (to - from) * smooth(p));
      if (p < 1) animation = requestAnimationFrame(step);
      else {
        animation = 0;
        repaint();
        if (manual && !watching) film.pause();
        manual = false;
      }
    };
    animation = requestAnimationFrame(step);
  }
  function showFilm(t, withSound) {
    cancelMove();
    restoreFocus = false;
    manual = withSound && !watching;
    if (withSound) {
      soundChosen = true;
      if (t === 0) explicitMute = false;
      film.muted = explicitMute;
      if (!film.muted && !film.volume) film.volume = 1;
      // A short handle on chapter jumps keeps the first words in view as
      // the viewport travels back to the player.
      film.currentTime = watching || reduced.matches ? t : Math.max(0, t - .15);
      listen();
      if (watching) controls.focus({preventScroll: true});
      repaint();
    }
    glide(intro.offsetTop + distance + Math.floor(hold * .28));
  }
  function returnHome() {
    cancelMove();
    manual = false;
    restoreFocus = true;
    if (location.hash === '#cinema' || location.hash === '#chapters')
      history.replaceState(history.state, '', location.pathname + location.search);
    film.pause();
    if (film.currentTime) film.currentTime = 0;
    pauseReason = '';
    glide(0);
  }
  function toggle() {
    if (film.paused) {
      listen();
    } else {
      pauseReason = 'manual';
      film.pause();
    }
    showControls();
  }
  function showControls() {
    clearTimeout(timer);
    theater.classList.remove('quiet');
    if (!touch.matches && !film.paused && !seekByHand && (soundChosen || !film.muted))
      timer = setTimeout(() => theater.classList.add('quiet'), 2400);
  }
  function refreshPlayback() {
    play.hidden = !film.paused || !!film.error;
    icon(controls, film.paused ? 'play' : 'pause',
      film.ended ? 'Replay film' : film.paused ? 'Play film' : 'Pause film');
    play.setAttribute('aria-label', film.ended ? 'Replay film' : 'Play film');
    showControls();
  }
  function refreshVolume() {
    const muted = film.muted || !film.volume;
    icon(audio, muted ? 'mute' : 'volume', muted ? 'Enable sound' : 'Mute');
    const prompt = muted && !soundChosen;
    audio.classList.toggle('prompt', prompt);
    audio.querySelector('span').hidden = !prompt;
    showControls();
  }
  function positionMenu() {
    if (!options.open) return;
    options.classList.toggle('above', options.getBoundingClientRect().bottom + $('.choose').offsetHeight + 28 > height);
  }
  function updateStrip() {
    const max = strip.scrollWidth - strip.clientWidth;
    browse.hidden = max < 2;
    prev.disabled = strip.scrollLeft < 2;
    next.disabled = strip.scrollLeft > max - 2;
    const ratio = strip.clientWidth / strip.scrollWidth;
    browse.querySelector('span').style.transform =
      'translateX(' + (100 * strip.scrollLeft / strip.scrollWidth) + '%) scaleX(' + ratio + ')';
  }
  const timestamp = seconds => {
    const n = Math.max(0, Math.floor(seconds || 0));
    return [Math.floor(n / 60), n % 60].map(value => String(value).padStart(2, '0')).join(':');
  };
  const updateTime = () => {
    const t = film.currentTime;
    const duration = Number.isFinite(film.duration) && film.duration > 0 ? film.duration : Number(scrub.max);
    scrub.max = duration;
    if (!seekByHand) scrub.value = t;
    scrub.style.setProperty('--fill', (100 * Number(scrub.value) / duration) + '%');
    $('#position').textContent = timestamp(film.ended ? Math.round(duration) : t);
    scrub.setAttribute('aria-valuetext', timestamp(t) + ' of ' + timestamp(Math.round(duration)));
  };
  function revealStrip(direction) {
    const items = strip.querySelectorAll('a');
    const step = items[1].offsetLeft - items[0].offsetLeft;
    strip.scrollBy({
      left: direction * step * Math.max(1, Math.floor(strip.clientWidth / step) - 1),
      behavior: reduced.matches ? 'instant' : 'smooth'
    });
  }
  // A single on-demand contact sheet previews a chapter without starting
  // another video, fetching a second stream or changing playback position.
  function enableSkimming() {
    if (saveData) return;
    const sheet = new Image();
    sheet.className = 'preview';
    sheet.alt = '';
    let selected = null, current = -1, start = 0, timer = 0;
    function stop() {
      clearTimeout(timer);
      sheet.remove();
      selected?.classList.remove('skimming');
      selected = null;
      current = -1;
    }
    function show(frame) {
      if (frame === current) return;
      current = frame;
      const col = frame % 4, row = Math.floor(frame / 4);
      sheet.style.transform = 'translate(' + -25 * col + '%,' + -25 * row + '%)';
      selected.style.setProperty('--skim', (frame + 1) / 16);
    }
    function playFrame(n) {
      if (!selected || reduced.matches) return stop();
      show(n);
      if (n < 15) timer = setTimeout(() => playFrame(n + 1), 105);
    }
    for (const shot of strip.querySelectorAll('.shot')) {
      const panel = shot.querySelector('div');
      shot.addEventListener('pointerenter', event => {
        if (event.pointerType !== 'mouse' || reduced.matches) return;
        stop();
        selected = shot;
        start = event.clientX;
        // Ignore flyovers while scrolling the strip.
        timer = setTimeout(async () => {
          sheet.src = shot.dataset.preview;
          try { await sheet.decode(); } catch { return; }
          if (selected !== shot || reduced.matches) return;
          panel.append(sheet);
          shot.classList.add('skimming');
          playFrame(0);
        }, 140);
      });
      shot.addEventListener('pointermove', event => {
        if (selected !== shot || !sheet.isConnected) return;
        if (timer && Math.abs(event.clientX - start) < 6) return;
        clearTimeout(timer);
        timer = 0;
        const box = panel.getBoundingClientRect();
        show(Math.min(15, Math.floor(16 * clamp((event.clientX - box.x) / box.width))));
      });
      shot.addEventListener('pointerleave', stop);
      shot.addEventListener('click', stop);
    }
    reduced.addEventListener('change', stop);
    document.addEventListener('visibilitychange', stop);
  }
  enableSkimming();
  options.addEventListener('toggle', positionMenu);
  document.addEventListener('click', event => {
    if (!options.contains(event.target) || event.target.closest('a')) options.open = false;
  });
  document.addEventListener('focusin', event => {
    if (!options.contains(event.target)) options.open = false;
  });
  document.addEventListener('keydown', event => {
    if (event.key === 'Escape' && options.open) {
      options.open = false;
      options.querySelector('summary').focus();
      return;
    }
    if (!watching || event.metaKey || event.altKey || event.ctrlKey) return;
    if (event.key === 'Escape' && !document.fullscreenElement) returnHome();
    if (event.target.closest('input,a,summary')) return;
    if (event.key === 'ArrowRight' || event.key === 'ArrowLeft') {
      event.preventDefault();
      film.currentTime = Math.max(0, Math.min(Number(scrub.max),
        film.currentTime + (event.key === 'ArrowRight' ? 5 : -5)));
      showControls();
    } else if (event.key === ' ' && !event.target.closest('button')) {
      event.preventDefault();
      toggle();
    }
  });
  if (!reel || !film.canPlayType('video/mp4')) {
    $('.scroll').lastChild.textContent = 'Explore chapters';
    return;
  }
  document.documentElement.classList.add('has-film');
  $('.scroll').href = '#cinema';
  theater.hidden = false;
  window.addEventListener('wheel', cancelMove, {passive: true});
  window.addEventListener('touchstart', cancelMove, {passive: true});
  window.addEventListener('scroll', repaint, {passive: true});
  window.addEventListener('resize', resize);
  reduced.addEventListener('change', resize);
  stage.addEventListener('click', event => {
    if (!stage.classList.contains('between') || event.target.closest('button, input, summary, a')) return;
    showFilm(0, true);
  });
  document.addEventListener('visibilitychange', () => {
    if (document.hidden) {
      if (!film.paused) {
        pauseReason = 'hidden';
        film.pause();
      }
      return;
    }
    if (watching && pauseReason === 'hidden') listen();
    if (!watching && pauseReason === 'hidden') pauseReason = '';
    repaint();
  });
  $('.scroll').addEventListener('click', event => {
    if (event.ctrlKey || event.metaKey || event.shiftKey) return;
    event.preventDefault();
    showFilm(0, false);
  });
  document.querySelectorAll('[data-time]').forEach(link => {
    link.addEventListener('click', event => {
      if (event.ctrlKey || event.metaKey || event.shiftKey) return;
      event.preventDefault();
      showFilm(Number(link.dataset.time), true);
    });
  });
  for (const item of [film, controls, play]) item.addEventListener('click', toggle);
  for (const event of ['play', 'pause', 'playing', 'ended']) film.addEventListener(event, refreshPlayback);
  for (const event of ['timeupdate', 'loadedmetadata', 'durationchange']) film.addEventListener(event, updateTime);
  film.addEventListener('volumechange', refreshVolume);
  film.addEventListener('error', () => {
    status.hidden = false;
    refreshPlayback();
  });
  theater.addEventListener('pointermove', showControls);
  theater.addEventListener('focusin', showControls);
  exit.addEventListener('click', async () => {
    if (document.fullscreenElement) await document.exitFullscreen();
    returnHome();
  });
  audio.addEventListener('click', () => {
    soundChosen = true;
    explicitMute = !film.muted && film.volume > 0;
    film.muted = explicitMute;
    if (!explicitMute && !film.volume) film.volume = 1;
    refreshVolume();
  });
  scrub.addEventListener('pointerdown', () => { seekByHand = true; showControls(); });
  for (const event of ['pointerup','pointercancel','change','blur'])
    scrub.addEventListener(event, () => { seekByHand = false; showControls(); });
  scrub.addEventListener('input', () => {
    film.currentTime = Number(scrub.value);
    updateTime();
  });
  full.hidden = !(document.fullscreenEnabled || film.webkitEnterFullscreen);
  full.addEventListener('click', async () => {
    try {
      if (document.fullscreenElement) await document.exitFullscreen();
      else if (document.fullscreenEnabled) await theater.requestFullscreen();
      else film.webkitEnterFullscreen();
    } catch { full.hidden = true; }
  });
  document.addEventListener('fullscreenchange', () => {
    const active = document.fullscreenElement;
    icon(full, active ? 'shrink' : 'expand', active ? 'Exit full screen' : 'Full screen');
    if (!active) resize();
  });
  strip.addEventListener('scroll', updateStrip, {passive: true});
  prev.addEventListener('click', () => revealStrip(-1));
  next.addEventListener('click', () => revealStrip(1));
  refreshVolume();
  refreshPlayback();
  updateTime();
  resize();
  // Browser scroll restoration can run after the initial fragment scroll.
  // Correct an interrupted transition on a fresh deep link, preserving bfcache.
  if (location.hash === '#cinema') {
    const openFilm = () => {
      scrollTo(0, intro.offsetTop + distance);
      repaint();
    };
    openFilm();
    window.addEventListener('pageshow', e => {
      if (!e.persisted) requestAnimationFrame(() => {
        if (location.hash === '#cinema' && !watching && !animation && progress > 0) openFilm();
      });
    }, {once: true});
  }
})();
