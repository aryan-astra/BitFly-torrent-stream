/* BitFly's live scene. Coordinate space is independent of device pixel ratio. */
(() => {
  'use strict';
  const {sin, cos, pow, PI, min, max} = Math;
  const mix = (a, b, p) => a + (b - a) * p;
  let seed = 14781;
  const rand = () => ((seed = Math.imul(seed, 1664525) + 1013904223 >>> 0) / 4294967296);
  const stars = Array.from({length: 610}, () => [rand(), rand(), rand(), rand(), rand()]);
  const threads = Array.from({length: 48}, () => [
    (rand() - .53) * 1.9, rand() * .35 + .65, rand() * PI * 2, .025 + .055 * rand()
  ]);
  const bits = Array.from({length: 150}, () => [
    rand(), rand(), rand() * 6, rand() > .5 ? '1' : '0', rand()
  ]);
  const black = '#070708';
  let glint;
  function spark(ctx, x, y, radius, light) {
    if (radius < .2 || light < .012) return;
    if (!glint) {
      glint = document.createElement('canvas');
      glint.width = glint.height = 26;
      const gc = glint.getContext('2d');
      const gradient = gc.createRadialGradient(13,13,0,13,13,13);
      gradient.addColorStop(0,'#fff');
      gradient.addColorStop(.12,'#fdfbf5e8');
      gradient.addColorStop(.23,'#fcfbf856');
      gradient.addColorStop(.55,'#edf1fa1a');
      gradient.addColorStop(1,'#edf1fa00');
      gc.fillStyle=gradient;
      gc.fillRect(0,0,26,26);
    }
    ctx.globalAlpha = min(1, light);
    ctx.drawImage(glint,x-radius,y-radius,radius*2,radius*2);
  }
  function halo(ctx, x, y, rx, ry, alpha) {
    ctx.save();
    ctx.translate(x,y);
    ctx.scale(rx,ry);
    const gradient=ctx.createRadialGradient(0,0,0,0,0,1);
    gradient.addColorStop(0,'rgba(240,244,250,' + alpha + ')');
    gradient.addColorStop(.5,'rgba(228,230,240,' + alpha*.39 + ')');
    gradient.addColorStop(1,'rgba(213,222,243,0)');
    ctx.fillStyle=gradient;
    ctx.fillRect(-1,-1,2,2);
    ctx.restore();
  }
  function beam(ctx, x, y, w, q, t) {
    const pulse=.8+.2*sin(t*2.8);
    halo(ctx,x+w*.48,y,w,.05*q,.043*pulse);
    halo(ctx,x+w*.64,y,w,.011*q,.155*pulse);
    const light=ctx.createLinearGradient(x,y,x+w,y);
    light.addColorStop(0,'#fffc');
    light.addColorStop(.76,'#fff');
    light.addColorStop(1,'#f2f6ff85');
    ctx.fillStyle=light;
    ctx.fillRect(x,y-q*.00078,w,q*.00156);
    halo(ctx,x+(t*.25%1)*w,y,w*.16,q*.003,.36);
  }
  // p = 1 is shared with the first frame of the film.
  function drawFlight(ctx, w, h, t=0, p=1, px=0, py=0, zoom=1) {
    const portrait=w<=h;
    const movieWidth=min(w,h*16/9);
    const q=mix(portrait ? min(w*.87,h*.395) : min(w*.514,h*.83),movieWidth*.454,p);
    const x=w*mix(portrait ? .498 : .706,.5,p)+px*q*.027;
    const y=h*mix(portrait ? .306 : .5,.5,p)+py*q*.029+q*.008*sin(t*1.7);
    const origin=x-.08*q;
    const focalY=y-.023*q;
    const rush=sin(PI*p)**2;
    ctx.save();
    ctx.fillStyle=black;
    ctx.fillRect(0,0,w,h);
    ctx.translate(x,y);
    ctx.scale(zoom,zoom);
    ctx.translate(-x,-y);
    halo(ctx,x+px*55,y+py*48,q*.85,q*.71,.07);
    halo(ctx,x+.24*q,y-.27*q,q*.43,q*.48,.038);
    halo(ctx,x-.31*q,y+.14*q,q*.39,q*.22,.045);
    ctx.save();
    for (const [u,v,d,s,op] of stars) {
      const drift=t*(.009+.014*s);
      const a=(u+drift)%1;
      const depth=1+rush*d*d*1.25;
      const dx=(a-.50)*q*2.55*depth;
      const dy=((v-.52)*1.67+.014*sin(d*8+t*.6))*q*depth;
      const falloff=sin(a*PI)*sin(v*PI);
      const radius=q*(.0011+.0042*pow(d,3)+.013*pow(s,22));
      spark(ctx,x+dx+px*q*.082*d,y+dy+py*q*.067*d,radius*depth,
        (.23+.65*op)*(.78+.21*sin(23*s+t*1.6))*falloff);
    }
    ctx.restore();
    // Approach paths fan out above and below the type, narrowing near the wing hinge.
    ctx.save();
    const span=q*.88;
    const ink=ctx.createLinearGradient(origin-span,0,origin,0);
    ink.addColorStop(0,'#dadce100');
    ink.addColorStop(.55,'#eceef6bc');
    ink.addColorStop(1,'#fffe');
    ctx.strokeStyle=ink;
    ctx.lineWidth=max(.36,q*.00074);
    for (const [u,s,phase,o] of threads) {
      const bend=sin(phase+.66*t)*.069;
      ctx.globalAlpha=o;
      ctx.beginPath();
      ctx.moveTo(origin-span,focalY+q*(u+bend));
      ctx.bezierCurveTo(origin-span*.52,focalY+q*(u*s*.85-bend),
        origin-span*.47,focalY+q*(.03*u+bend*.36),origin,focalY);
      ctx.stroke();
    }
    ctx.fillStyle='#f8f8f9';
    ctx.textAlign='center';
    ctx.font='500 '+max(6,q*.012)+'px monospace';
    for (const [u,s,phase,char,d] of bits) {
      const a=1-((u+t*(.07+d*.052))%1);
      const rise=(s-.54)*q*1.54;
      const dx=span*a, dy=rise*a*a*(1.66-.66*a)+sin(phase+t)*q*.031*a;
      const fade=sin(a*PI)*(.055+.47*d*d);
      if (d>.54) {
        ctx.globalAlpha=fade;
        ctx.fillText(char,origin-dx,focalY+dy);
      } else {
        spark(ctx,origin-dx,focalY+dy,q*.006,fade*2);
      }
    }
    ctx.restore();
    beam(ctx,origin,focalY,w-origin+2,q,t);
    ctx.save();
    ctx.translate(x,y);
    ctx.rotate(px*.047+sin(t*.83)*.022-rush*.23);
    ctx.scale(1-px*.025,1+py*.022);
    window.drawButterfly(ctx,0,0,q,t);
    ctx.restore();
    ctx.restore();
  }
  window.drawFlight=drawFlight;
})();
