/* The scroll scene resolves to the same drawing and camera as frame zero. */
(() => {
  'use strict';
  const $ = (selector) => document.querySelector(selector);
  const intro = $('#intro');
  const canvas = $('#silk');
  const landing = $('.landing');
  const theater = $('#theater');
  const film = $('video');
  const ctx = canvas.getContext('2d', { alpha: false });
  const options = $('#options');
  const reduced = matchMedia('(prefers-reduced-motion: reduce)');
  const saveData = Boolean(navigator.connection?.saveData);
  const clamp = v => Math.max(0, Math.min(1, v));
  const smooth = s => s * s * (3 - 2 * s);
  const between = (v, a, b) => smooth(clamp((v - a) / (b - a)));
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
  let width, height, distance, hold, box, dpr;
  let x = 0, y = 0, dx = 0, dy = 0, elapsed = 0, last = 0;
  let frame = 0, animation = 0, progress = 0, visible = true, watching = false;
  let wingTarget = null;
  let manual = false, pauseReason = '', soundChosen = false, timer = 0, seekByHand = false;
  let restoreFocus = false;
  let activeSound = false;
  const exists = !!ctx && !!window.drawFlight;
  const bg = (v) => { if (exists) canvas.style.opacity = v; };
  const wake = () => {
    if (!frame && !document.hidden) frame = requestAnimationFrame(draw);
  };
  const repaint = () => {
    box = intro.getBoundingClientRect();
    const delta = -box.top;
    progress = clamp(delta / distance);
    visible = delta < distance + hold + height && box.top < height;
    updateFilm(delta);
    wake();
  };
  const resize = () => {
    const focused = document.fullscreenElement;
    if (focused) return;
    width = document.documentElement.clientWidth;
    height = document.documentElement.clientHeight;
    distance = reduced.matches ? height : Math.round(Math.max(420, height * .98));
    hold = reduced.matches ? 0 : Math.round(height * .28);
    for (const [key, value] of Object.entries({stage: height, distance, hold}))
      intro.style.setProperty('--' + key, value + 'px');
    dpr = Math.min(window.devicePixelRatio || 1, 2, Math.sqrt(3000000 / (width * height)));
    if (exists) {
      canvas.width = Math.round(width * dpr);
      canvas.height = Math.round(height * dpr);
      ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
    }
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
    const scene = progress >= .992 && delta < distance + hold + height * .52;
    if (progress > .2 && !saveData && !reduced.matches && film.preload === 'none')
      film.preload = 'metadata';
    const wasFocused = theater.contains(document.activeElement);
    const faded = progress >= (reduced.matches ? .99 : .56);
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
          film.muted = !soundChosen || !activeSound;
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
    const p = reduced.matches ? Number(progress >= .99) : between(progress, .86, 1);
    theater.style.opacity = p;
    if (progress < .025 && !manual && !watching && film.ended) {
      film.currentTime = 0;
      pauseReason = '';
    }
    if (progress < .025 && !manual && pauseReason === 'gesture') pauseReason = '';
    if (!visible || watching) last = 0;
  }
  function draw(now) {
    frame = 0;
    if (!visible || document.hidden || !exists || progress >= 1) {
      if (progress >= 1) bg(0);
      return;
    }
    const p = reduced.matches ? 0 : between(progress, 0, .96);
    const dt = last ? Math.min(60, now - last) : 16;
    last = now;
    if (!reduced.matches) elapsed += dt * .00078 * (1 - p);
    const lag = 1 - Math.exp(-dt / 153);
    x += (dx - x) * lag;
    y += (dy - y) * lag;
    const move = reduced.matches ? 0 : 1 - p;
    const butterfly = reduced.matches ? 0 : elapsed;
    // Settle near an open-wing pose without winding the whole animation backwards.
    if (!p) wingTarget = null;
    else if (wingTarget === null) wingTarget = Math.round(butterfly / 3.28) * 3.28;
    const phase = butterfly + ((wingTarget ?? butterfly) - butterfly) * p;
    const clock = phase + (manual && film.currentTime < 1 ? film.currentTime * .96 * p : 0);
    const zoom = 1 + Math.sin(p * Math.PI) ** 2 * .46;
    const away = between(p, .015, .57);
    const lift = between(p, .014, .46);
    const portrait = width <= height;
    $('.intro-copy').style.transform = 'translate3d(' + (-away * (portrait ? 0 : 18)) + 'vw,' +
      (-50 + away * (portrait ? 35 : -8)) + '%,0) scale(' + (1 - away * .12) + ')';
    $('.intro-copy').style.opacity = 1 - away;
    $('.mast').style.transform = 'translateY(' + (-lift * 68) + '%)';
    $('.footline').style.transform = 'translateY(' + (lift * 92) + '%)';
    $('.mast').style.opacity = $('.footline').style.opacity = 1 - lift;
    bg(1);
    window.drawFlight(ctx, width, height, clock, p, x * move, y * move, zoom);
    if (!reduced.matches && !watching) wake();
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
    const duration = to > from ? 820 : 650;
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
      activeSound = true;
      film.muted = false;
      film.currentTime = t;
      listen();
      if (watching) controls.focus({preventScroll: true});
    }
    glide(intro.offsetTop + distance + Math.floor(hold * .28));
  }
  function returnHome() {
    cancelMove();
    manual = false;
    restoreFocus = true;
    film.pause();
    if (film.currentTime) film.currentTime = 0;
    pauseReason = '';
    glide(0);
  }
  function toggle() {
    if (film.paused) {
      if (!soundChosen) {
        film.muted = false;
        activeSound = soundChosen = true;
      }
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
    if (!film.paused && !seekByHand && (soundChosen || !film.muted))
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
    const duration = Number.isFinite(film.duration) ? film.duration : 123.6;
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
    if (event.target.closest('button,input,a,summary')) return;
    if (event.key === ' ') {
      event.preventDefault();
      toggle();
    } else if (event.key === 'ArrowRight' || event.key === 'ArrowLeft') {
      film.currentTime = Math.max(0, film.currentTime + (event.key === 'ArrowRight' ? 5 : -5));
      showControls();
    }
  });
  if (!exists || !film.canPlayType('video/mp4')) {
    if (exists) {
      canvas.width = canvas.clientWidth;
      canvas.height = canvas.clientHeight;
      window.drawFlight(ctx, canvas.width, canvas.height, 0, 0);
    }
    $('.scroll').href = '#chapters';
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
  landing.addEventListener('pointermove', event => {
    if (event.pointerType !== 'mouse' || reduced.matches) return;
    dx = 2 * event.clientX / width - 1;
    dy = 2 * event.clientY / height - 1;
  });
  landing.addEventListener('pointerleave', () => { dx = dy = 0; });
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
    last = 0;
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
    activeSound = film.muted || !film.volume;
    film.muted = !activeSound;
    if (activeSound && !film.volume) film.volume = 1;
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
})();
