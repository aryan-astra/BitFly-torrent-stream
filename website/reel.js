/* A continuous strip of 35 mm negative. Adjacent cells share both corners
   of their join. The gate stays flat so the video and its poster coincide. */
(() => {
  'use strict';
  const clamp = v => Math.max(0, Math.min(1, v));
  const mix = (a, b, t) => a + (b - a) * t;
  function ease(t, a, b) {
    const p = clamp((t - a) / (b - a));
    return p * p * (3 - 2 * p);
  }

  // Project a rectangular negative between two vertical edges. A single
  // homography keeps the print, sprockets and image on the same surface.
  const width = 984, height = 632;
  const project = (el, left, right) => {
    const q = left.h / right.h;
    const x = left.x;
    const y = left.y - left.h / 2;
    const a = (right.x * q - x) / width;
    const b = ((right.y - right.h / 2) * q - y) / width;
    el.style.transform = 'matrix3d(' + [a,b,0,(q-1)/width, 0,left.h/height,0,0, 0,0,1,0, x,y,0,1].join(',') + ')';
  };

  window.createReel = (stage, film) => {
    const get = selector => stage.querySelector(selector);
    const roll = get('.negative');
    const strip = get('.reel');
    const title = get('h1');
    const mast = get('.mast');
    const copy = get('.intro-copy');
    const foot = get('.footline');
    const play = get('.watch');
    const cells = new Map(Array.from(roll.children, cell => [Number(cell.dataset.cell), cell]));
    const started = performance.now();
    let x = 0, y = 0, px = 0, py = 0;
    let last = 0, frame = 0, w = 0, h = 0, fit = 0, unit = 0, lift = 0;
    let progress = 0, reduced = false, visible = false, entered = false;
    const wake = () => {
      if (!frame && visible && !document.hidden) frame = requestAnimationFrame(paint);
    };
    const curved = window.curvedStock?.(strip, cells, wake);
    const edge = (node, p, offset) => {
      node.style.opacity = 1 - p;
      node.style.transform = 'translate3d(0,' + p * offset + 'px,0)';
    };

    function paint(now) {
      frame = 0;
      if (!visible || document.hidden) return;
      const snap = reduced || progress >= 1;
      const dt = last ? Math.min(64, now - last) : 16;
      last = now;
      const catchUp = snap ? 1 : 1 - Math.exp(-dt / 138);
      x = mix(x, px, catchUp);
      y = mix(y, py, catchUp);
      const t = reduced ? Number(progress > .98) : progress;
      if (snap || t > .02) entered = true;
      const entrance = entered ? 1 : clamp((now - started) / 1250);
      const wind = Math.pow(1 - entrance, 3) * Math.cos(entrance * Math.PI * 2.25);
      const p = ease(t, .04, .955);
      const sail = (1 - ease(t, 0, .6)) * (reduced ? 0 : 1);
      const arc = Math.sin(p * Math.PI);
      const narrow = w / h < .68;
      const centerX = w / 2 + (wind * 1.18 + x * .104 * sail - arc * .12) * unit;
      const centerY = h * (.5 + (narrow ? -.015 : .034) * (1 - p)) +
        (wind * .075 + y * .016 * sail) * unit - lift * p;
      const angle = (narrow ? -5 : -2.45) * (1 - p) +
        .67 * x * sail + wind * 5 + arc * 3.9;
      const scale = mix(unit, fit, p) / 960;
      const pose = 'translate3d(' + centerX + 'px,' + centerY + 'px,0) rotate(' + angle + 'deg)';
      roll.style.transform = pose;
      film.style.transform = 'translate(-50%,-50%) ' + pose + ' scale(' + scale * 960 / fit + ')';
      strip.style.opacity = 1 - ease(t, .83, .974);
      play.style.opacity = 1 - ease(t, .01, .20);
      stage.style.setProperty('--lights', ease(t, .06, .77));
      const leave = ease(t, .01, .42);
      edge(mast, leave, -h * .13);
      edge(foot, leave, h * .14);
      edge(copy, ease(t, .025, .49), h * .26);
      const drift = ease(t, 0, .52);
      title.style.transform = 'translate3d(' + (-x * 10 * sail) + 'px,' +
        (-h * .23 * drift - y * 4 * sail) + 'px,0) scale(' + (1 + drift * .22) + ')';
      title.style.opacity = 1 - drift;
      if (t < .98) {
        const pitch = width * scale;
        const high = height * scale;
        const mid = {x: pitch / 2, h: high, y: 0};
        project(cells.get(0), {...mid, x: -mid.x}, mid);
        const drawn = curved?.(w, h, centerX, centerY, angle, pitch, p, arc, x * sail, y * sail);
        if (!drawn) for (const side of [-1, 1]) {
          let prev = {...mid, x: mid.x * side};
          for (let i = 1; i <= 4; ++i) {
            const pull = (side * x * .057 + y * .022) * sail;
            const bend = (1 - p) * ([0, .18, .31, .23, .04][i] +
              (Math.sin(i * 1.7 + x * 1.6) * .046 + pull) * sail);
            const rise = [0,.084,.16,.20,.09][i] - side * .052 +
              y * sail * .027 * i + .025 * Math.sin(wind * 2 + side * x * sail + i);
            const next = {
              x: prev.x + side * pitch * mix([0,.85,.72,.69,.78][i] - pull, .99, p),
              y: pitch * (-rise * (1 - p) + arc * (.20 * side - .055) * i),
              h: high * (1 - bend)
            };
            const cell = cells.get(i * side);
            if (side === 1) project(cell, prev, next);
            else project(cell, next, prev);
            prev = next;
          }
        }
      }
      if (!snap && (entrance < 1 || Math.abs(x - px) + Math.abs(y - py) > .001)) wake();
    }
    stage.addEventListener('pointermove', e => {
      if (e.pointerType !== 'mouse' || progress >= .61 || reduced) return;
      px = (e.clientX / w - .5) * 2;
      py = (e.clientY / h - .5) * 2;
      wake();
    }, {passive: true});
    stage.addEventListener('pointerleave', () => { px = py = 0; wake(); });
    return {
      resize(screenWidth, screenHeight, controlsHeight = 0) {
        w = screenWidth;
        h = screenHeight;
        unit = Math.min(w * .78, h * (h < 452 ? .452 : .504));
        // Only shift the final frame if the controls would cover captions.
        const room = Math.max(h / 2, h - controlsHeight);
        fit = Math.min(w, room * 16 / 9);
        lift = Math.max(0, (h + fit * 9 / 16) / 2 - room);
        film.style.width = fit + 'px';
        stage.classList.add('projected');
      },
      move(amount, active, limitMotion) {
        progress = amount;
        reduced = limitMotion;
        visible = active;
        if (!visible) last = 0;
        wake();
      }
    };
  };
})();
