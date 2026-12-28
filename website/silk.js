/* Silver swallowtail. Geometry is in local wing coordinates, hinge at (0, 0). */
(() => {
  'use strict';
  const {sin, cos, PI, pow, exp, sqrt, floor, abs, min, max} = Math;
  const white = '#f7fcff', mist = '#cbd9e2', shade = '#060a0f';
  const mix = (a, b, t) => a + (b - a) * t;
  const between = (a, b, t) => [mix(a[0], b[0], t), mix(a[1], b[1], t)];
  const sat = v => min(1, max(0, v));
  const peak = (t, x, w) => exp(-(((t - x) / w) ** 2));
  function stream(seed) {
    return () => {
      seed ^= seed << 13; seed ^= seed >>> 17; seed ^= seed << 5;
      return (seed >>> 0) / 4294967296;
    };
  }
  function cubic([x, y, ax, ay, bx, by, h, k]) {
    return t => {
      const s = 1 - t, a = s*s*s, b = 3*s*s*t, c = 3*s*t*t, d = t*t*t;
      return [a*x+b*ax+c*bx+d*h, a*y+b*ay+c*by+d*k];
    };
  }
  const offset = (f, x, y) => t => {
    const p = f(t);
    return [p[0] + x, p[1] + y];
  };

  // The ends of the radial veins are also the tips of the scallops.
  const fore = {
    box: [-6, -338, 522, 399],
    ribs: [
      [5,-16, 115,-194, 332,-311, 501,-325],
      [6,-15, 118,-166, 319,-242, 498,-266],
      [6,-13, 123,-153, 319,-213, 483,-210],
      [7,-12, 122,-145, 307,-177, 461,-155],
      [7,-9, 104,-112, 296,-154, 437,-100],
      [8,-5, 120,-103, 270,-110, 418,-48],
      [8,-3, 137,-92, 284,-70, 390,1],
      [7,0, 120,-64, 222,-37, 348,34],
      [8,4, 108,-24, 193,5, 286,47],
      [8,9, 76,14, 154,35, 201,38]
    ],
    border: [
      [511,-325, 503,-283, 498,-266],
      [489,-252, 484,-228, 483,-210],
      [472,-195, 462,-171, 461,-155],
      [450,-144, 439,-117, 437,-100],
      [426,-89, 418,-65, 418,-48],
      [404,-36, 397,-12, 390,1],
      [377,8, 365,29, 348,34],
      [325,37, 313,50, 286,47],
      [258,40, 232,47, 201,38],
      [113,23, 79,19, 8,9]
    ],
    disc: [
      [7,-12, 85,-105, 181,-157, 258,-178],
      [8,-3, 92,-59, 157,-71, 223,-76]
    ],
    cap: [[247,-161, 261,-153, 253,-137], [238,-120, 247,-116, 241,-103],
          [229,-94, 231,-88, 223,-76]],
    markings: [.89,.81,.74,.69,.65,.65,.69,.74,.8]
  };
  const hind = {
    box: [-6, -29, 363, 411],
    ribs: [
      [6,-8, 109,-28, 238,-4, 320,27],
      [7,-3, 126,3, 250,38, 341,86],
      [8,2, 121,12, 272,80, 341,144],
      [7,3, 114,30, 265,120, 322,193],
      [7,4, 113,43, 233,144, 291,227],
      [7,5, 97,54, 218,173, 254,245],
      [6,5, 99,88, 188,179, 220,258],
      [6,5, 95,91, 148,207, 170,272],
      [5,7, 68,94, 112,193, 124,266],
      [5,8, 42,81, 79,194, 81,235],
      [4,8, 22,93, 48,151, 46,193],
      [4,8, 25,87, 15,102, 19,125]
    ],
    border: [
      [333,46, 343,67, 341,86],
      [337,109, 350,127, 341,144],
      [329,157, 335,181, 322,193],
      [304,200, 310,217, 291,227],
      [274,225, 272,244, 254,245],
      [228,255, 263,330, 260,365],
      [253,373, 242,334, 237,315],
      [230,285, 225,269, 220,258],
      [201,255, 193,279, 170,272],
      [152,261, 144,280, 124,266],
      [115,248, 97,253, 81,235],
      [76,217, 52,218, 46,193],
      [39,168, 23,161, 19,125],
      [14,72, 7,34, 4,8]
    ],
    disc: [[7,2, 80,15, 170,56, 203,85], [6,5, 57,55, 102,106, 119,136]],
    cap: [[182,84, 184,102, 165,104], [140,104, 143,131, 119,136]],
    markings: [.73,.69,.66,.64,.63,.61,.62,.63,.67,.66,.69]
  };

  function layer([x,y,w,h]) {
    const el = document.createElement('canvas');
    el.width = 2*w; el.height = 2*h;
    const g = el.getContext('2d');
    g.setTransform(2,0,0,2,-2*x,-2*y);
    g.lineJoin = g.lineCap = 'round';
    return {el, g, box:[x,y,w,h], stars:[]};
  }
  function fill(g, path, tint, alpha) {
    g.fillStyle = tint; g.globalAlpha = sat(alpha); g.fill(path);
  }
  function stroke(g, path, width, alpha, tint = white) {
    g.strokeStyle = tint; g.lineWidth = width; g.globalAlpha = sat(alpha); g.stroke(path);
  }
  function thread(g, line, a, b, width, alpha, tint = white, count = 28) {
    const path = new Path2D();
    path.moveTo(...line(a));
    for (let n = 1; n <= count; n++) path.lineTo(...line(mix(a,b,n/count)));
    stroke(g,path,width,alpha,tint);
  }
  function glow(g, x, y, size, strength, tone = '241,249,255') {
    const gradient = g.createRadialGradient(x,y,0,x,y,size);
    gradient.addColorStop(0, 'rgba('+tone+',1)');
    gradient.addColorStop(.28, 'rgba('+tone+',.46)');
    gradient.addColorStop(1, 'rgba('+tone+',0)');
    g.fillStyle = gradient;
    g.globalAlpha = sat(strength);
    g.fillRect(x-size,y-size,size*2,size*2);
  }
  function dot(g, x, y, radius, opacity, tint = white) {
    g.fillStyle = tint; g.globalAlpha = sat(opacity);
    if (radius < .66) {
      g.fillRect(x-radius, y-radius, radius*2, radius*2);
    } else {
      g.beginPath(); g.arc(x,y,radius,0,PI*2); g.fill();
    }
  }

  function plate(shape, far) {
    const back = shape === hind;
    const surface = layer(shape.box);
    const {g, stars} = surface;
    const rng = stream((back ? 17379 : 8932) + (far ? 421 : 0));
    const scatter = () => rng()+rng()+rng()-1.5;
    const ribs = shape.ribs.map(cubic);
    const outline = new Path2D();
    outline.moveTo(...ribs[0](0));
    outline.bezierCurveTo(...shape.ribs[0].slice(2));
    const edge = [ribs[0]];
    let tip = ribs[0](1);
    for (const segment of shape.border) {
      outline.bezierCurveTo(...segment);
      edge.push(cubic([...tip,...segment]));
      tip = segment.slice(4);
    }
    outline.closePath();
    surface.outline = outline;
    // A halo sits behind the sharp rim. The film remains transparent between the veins.
    stroke(g,outline,7,.055);
    stroke(g,outline,3,.16);
    g.save(); g.clip(outline);
    fill(g,outline,shade,.72);
    const satin = g.createLinearGradient(0,0,back ? 290 : 438, back ? 182 : -252);
    [[0,.44],[.18,.06],[.4,.13],[.6,.02],[.71,.15],[.8,.035],[.96,.1],[1,.45]]
      .forEach(([n,o]) => satin.addColorStop(n,'rgba(167,182,194,'+o+')'));
    fill(g,outline,satin,.75);

    // Draw a short broken chain of beads along a curved rib.
    function pearls(line, count, jitter, radius, light, a=0, b=1) {
      for (let i=0; i<count; i++) {
        const t = mix(a,b,(i+rng())/count);
        const [px,py] = line(t);
        const x=px+scatter()*jitter, y=py+scatter()*jitter;
        const r=radius*(.18+1.04*pow(rng(),4));
        const strength=light*(.23+.83*rng());
        if (r>1.2 && rng()<.23) {
          glow(g,x,y,5*r,.19*strength);
          if (rng()<.43) stars.push([x,y,r,rng()*PI*2]);
        }
        dot(g,x,y,r,strength);
      }
    }

    function membrane(lo,hi,index,discal) {
      const locus = (t,u) => between(lo(t),hi(t),u);
      const rail = u => t => locus(t,u);
      const m = discal ? .82 : shape.markings[index];
      const intensity = (.69+.33*rng())*(discal ? .76 : 1);
      const fold = .14+.47*rng();
      // Uneven bundles of longitudinal threads gather toward the arched folds.
      for (let k=0; k<(discal ? 92 : 42); k++) {
        const u=rng(), bend=(rng()-.5)*.21;
        const a=rng()*.33, b=(discal ? 1 : .86)+.15*rng();
        const ridge=peak(u,fold,.102)+.35*peak(u,.89,.2);
        const line = t => locus(t,u+bend*sin(PI*t)*sin(PI*u));
        thread(g,line,a,b,.24+rng()*.65,(.026+.21*ridge)*intensity, mist);
        if (k%3===0) thread(g,line,a+.07,m*.84,.29+rng()*.37,.14+.2*ridge);
      }
      // Irregular transverse struts are almost lost in the shadows.
      for (let j=0; j<13; j++) {
        const t=.18+.73*rng(), curl=.014+.024*rng();
        thread(g,u=>locus(t-curl*sin(PI*u)+u*.025,u),0,.95,.48,.06+rng()*.12,mist,10);
      }
      for (let i=0; i<(discal ? 1420 : 610); i++) {
        const t=rng(), u=rng();
        const [x,y]=locus(t,u);
        const glint=peak(u,fold,.12)+.59*peak(u,.06,.24)+.33*peak(t,.18,.14);
        const a=pow(rng(),2)*(.12+.73*glint)*intensity;
        dot(g,x,y,.24+pow(rng(),3)*.89,a);
      }
      if (discal) return;
      // Each pale marking grows from a densely seeded, concave dark field.
      const border = u => m+.073*pow(abs(2*u-1),1.7)+.011*sin(5*u+index);
      const trench = u => locus(border(u)+.055,u);
      thread(g,trench,.025,.985,19,.74,shade);
      thread(g,trench,.03,.99,.73,.35,mist);
      const span = back ? .1 : [.042,.101,.15,.19,.17,.12,.09,.06,.043][index];
      const tongue = u => t => {
        const v=.13+.72*u;
        const arch = pow(sin(PI*u),.68);
        return locus(border(v)-.009-span*t*arch,v+.037*sin(PI*t));
      };
      for (let j=0; j<34; j++) {
        const u=rng(), f=tongue(u);
        thread(g,f,0,.41+.59*rng(),.32+rng()*.83,.08+.4*pow(1-u,2),mist,7);
      }
      for (let j=0; j<200; j++) {
        const u=rng(), t=pow(rng(),1.82);
        const [x,y]=tongue(u)(t);
        dot(g,x+scatter()*2,y+scatter()*2,.33+pow(rng(),4)*1.25,
            intensity*(.13+.83*rng())*(1-t*.8));
      }
      // A fine row of detached half-moons between the submarginal band and the fringe.
      const crescent = u => locus((back ? .898 : .928)-.051*sin(PI*u), u);
      thread(g,crescent,.07,.93,6,.84,shade);
      thread(g,crescent,.16,.88,2.8,.26);
      thread(g,crescent,.15,.79,.78,.71);
      pearls(crescent,47,2.6,1.69,1,.11,.92);
      pearls(rail(.934),46,3.2,1.05,.59,.5,.97);
      if (back && index>=3 && index<=8 || !back && index<=2) {
        const [x,y] = locus(back ? .765 : .817,.53);
        const r = back && index===6 ? 11 : 3.2+rng()*3.9;
        glow(g,x,y,r*1.83,.35);
        dot(g,x,y,r,.97,shade);
        const ring = u => [x+cos(u*PI*2)*r,y+sin(u*PI*2)*r*.94];
        thread(g,ring,.4,1.04,1.2,.75);
        pearls(ring,28,1.7,1.15,.93,.38,1.12);
        glow(g,x-r*.24,y-r*.34,r*.79,.58);
        dot(g,x-r*.31,y-r*.39,r*.19,.96);
      }
    }
    for (let i=0; i<ribs.length-1; i++) membrane(ribs[i],ribs[i+1],i,false);
    function vein(line,weight,start=0) {
      thread(g,line,start,1,weight*5.5,.76,shade);
      thread(g,line,start,1,weight*3.7,.17,mist);
      thread(g,offset(line,-.76,-1.05),start,1,weight*1.23,.58);
      thread(g,offset(line,.45,.84),start,1,weight*.51,.63);
      for (let k=0; k<6; k++) {
        const a = mix(start,.9,rng());
        thread(g,line,a,min(1,a+.12),weight*.68,.22+.68*rng());
      }
      pearls(line,floor(250*(1-start)),3.5,1.61,.91,start);
      pearls(line,floor(110*(1-start)),9,1.22,.58,start);
    }
    ribs.slice(1).forEach((r,i) => vein(r,.93+.71*rng(),i<1 ? 0 : .04));
    // A large, kite-shaped discal cell covers the roots of the branching fan.
    const [upper,lower]=shape.disc.map(cubic);
    const cell=new Path2D();
    cell.moveTo(...upper(0)); cell.bezierCurveTo(...shape.disc[0].slice(2));
    let end=upper(1);
    const joints = shape.cap.map(seg => {
      cell.bezierCurveTo(...seg);
      const line = cubic([...end,...seg]); end=seg.slice(4);
      return line;
    });
    const lowerRail=shape.disc[1];
    cell.bezierCurveTo(...lowerRail.slice(4,6),...lowerRail.slice(2,4),...lower(0));
    cell.closePath();
    fill(g,cell,shade,.96);
    g.save(); g.clip(cell);
    membrane(upper,lower,0,true);
    const light = back ? [74,54] : [145,-94];
    glow(g,...light,84,.17);
    for(let i=0;i<25;i++) {
      const u=rng();
      const fiber=t=>between(upper(t),lower(t),u+sin(PI*t)*.09);
      thread(g,fiber,.1,.42+.53*rng(),.45,.11+rng()*.21);
      pearls(fiber,26,3,1.19,.59);
    }
    g.restore();
    vein(upper,1.37); vein(lower,1.52);
    joints.forEach(j => {
      thread(g,j,0,1,3,.75,shade);
      thread(g,j,0,1,.92,.72);
      pearls(j,33,2.9,1.47,.98);
    });
    if (back) {
      const tail=cubic([187,203, 234,245, 247,345, 259,366]);
      vein(tail,1.76);
      for (let i=0;i<18;i++) {
        const w=scatter()*7;
        thread(g,offset(tail,w,1),.11+rng()*.32,.91,.55,rng()*.44);
      }
    } else {
      const costa=cubic([6,-14, 129,-188, 349,-294, 501,-325]);
      vein(costa,1.7);
      for (let i=0;i<128;i++) {
        const a=(i+rng())/128;
        const [x,y] = ribs[0](a), [u,v] = costa(a+.013);
        thread(g,t=>[mix(x,u,t),mix(y,v,t)],0,1,.58,.21+rng()*.51,mist,2);
      }
    }
    // Hairs around the hinge and a directional highlight along the wing root.
    glow(g,12,0,back ? 135 : 148,.49);
    for (let i=0;i<380;i++) {
      const r=rng(), j=floor(r*(ribs.length-1));
      const length=.039+pow(rng(),2)*.305;
      const u=rng(), w=scatter()*7;
      thread(g,t=>{
        const [x,y] = between(ribs[j](t),ribs[j+1](t),u);
        return [x,y+w*sin(PI*t/length)];
      },0,length,.23+rng()*.93,.14+rng()*.63,white,9);
    }
    // Grazing light picks up the outer edge and the minute, broken silver fringe.
    stroke(g,outline,14,.1); stroke(g,outline,5,.26);
    stroke(g,outline,2.1,.93);
    edge.forEach((line,i) => {
      const scale = i===0 ? 7.3 : 1;
      pearls(line,floor(121*scale),4.8,1.97,1.17);
      pearls(line,floor(62*scale),16,1.43,.79);
      for(let j=0;j<55*scale;j++) {
        const t=rng(), [x,y]=line(t);
        const [tx,ty]=line(t+.003), dx=tx-x, dy=ty-y;
        const len=(2+pow(rng(),2)*12)/max(.01,sqrt(dx*dx+dy*dy));
        thread(g,s=>[x-s*(dy-.28*dx)*len,y+s*(dx+.28*dy)*len],0,1,.52,.06+.48*rng(),mist,1);
      }
    });
    const [hx,hy] = back ? (far ? [73,196] : [273,207]) : (far ? [344,-283] : [450,-182]);
    glow(g,hx,hy,112,.26);
    glow(g,hx,hy,41,.21);
    g.restore();
    return surface;
  }

  function body() {
    const surface=layer([-82,-85,164,270]);
    const {g}=surface, rng=stream(72047);
    function oval(x,y,a,b,tint,alpha=1) {
      const p=new Path2D();
      p.ellipse(x,y,a,b,0,0,2*PI); fill(g,p,tint,alpha);
      return p;
    }
    function shell(x,w) {
      const ramp=g.createLinearGradient(x-w,0,x+w,0);
      [[0,'#c7d0d5'],[.12,'#54616b'],[.31,'#18222b'],[.53,'#45515c'],
       [.73,'#c7d2db'],[.88,'#414d58'],[1,'#10161d']]
        .forEach(([s,c])=>ramp.addColorStop(s,c));
      return ramp;
    }
    function hairs(x,y,a,b,count) {
      for(let i=0;i<count;i++){
        const u=rng()*2*PI, r=sqrt(rng());
        const px=x+cos(u)*a*r, py=y+sin(u)*b*r;
        const l=1.1+pow(rng(),2)*7;
        const shine=peak(px,x+a*.56,a*.37);
        thread(g,t=>[px+(px-x)*l*t/a,py+l*t*(.75+.43*sin(u)+.32*t)],0,1,
          .23+rng()*.68,.2+.67*rng(),rng()<.4+shine*.56 ? white : shade,3);
      }
    }
    // Tapered, interleaved abdominal segments with a fine rim on the lit side.
    for(let i=8;i>=0;i--){
      const x=-i*.72+.041*i*i;
      const y=28+i*15.3, r=14.2-.46*i-.078*i*i;
      const part=oval(x,y,r,17,shell(x,r));
      stroke(g,part,1,.68,shade);
      thread(g,u=>[x+cos(u*PI)*r*.93,y+sin(u*PI)*11],.11,.89,.98,.54);
      for(let k=0;k<42;k++) {
        const q=(rng()-.5)*1.75;
        dot(g,x+r*q,y+(rng()-.5)*13,.31+.45*rng(),rng()*.92,rng()<.43 ? shade : white);
      }
    }
    oval(0,-42,15.1,16,shell(0,15));
    hairs(0,-41,14,14,155);
    for (const side of [-1,1]) {
      const x=side*12.1;
      oval(x,-45,6.3,8.7,'#070c11');
      glow(g,x+1,-48,6,.67);
      dot(g,x+1.5,-49,1.5,1);
      const leg=cubic([side*11,-24,side*27,-48,side*37,-53,side*39,-63]);
      thread(g,leg,0,1,2.2,.9,shade);
      thread(g,offset(leg,1,0),0,1,.87,.54);
    }
    const thorax=oval(0,-7,20,37,shell(0,20));
    stroke(g,thorax,3,.52,shade);
    hairs(0,-10,19.2,34,1100);
    glow(g,8,-15,27,.37);
    glow(g,8,-22,9,.33);
    return surface;
  }
  function antennae(g,t,alpha) {
    for(const side of [-1,1]) {
      const sway=sin(2.76*t+side)*2.2+4.5*sin(1.32*t);
      const feeler = cubic([side*6,-51,side*10,-111,side*54+sway,-156,
                            side*(side<0 ? 97 : 117)+sway,side<0 ? -168 : -149]);
      thread(g,feeler,0,1,3.1,alpha*.25,shade);
      thread(g,feeler,0,1,1.34,alpha*.79,mist);
      thread(g,feeler,.08,.34,.74,alpha*.81);
      thread(g,feeler,.91,1,2.7,alpha*.66,mist);
      thread(g,feeler,.965,.995,3.5,alpha*.87);
      const [x,y]=feeler(.99);
      glow(g,x,y,6,alpha*.29);
    }
  }

  // The static layers are sampled at twice the model resolution. Only the hinge
  // projection, moving specular reflection and a few pinpoint flashes are live.
  let cache;
  function drawButterfly(ctx,x,y,width,timeInSeconds=0) {
    if (!(width>0)) return;
    if (!cache) cache={
      fore:[plate(fore,true),plate(fore,false)],
      hind:[plate(hind,true),plate(hind,false)],
      body:body()
    };
    const t=timeInSeconds;
    const alpha=ctx.globalAlpha;
    function flap(time) {
      const p=2*PI*time/3.28;
      const wave=.5-.5*cos(p-.41*sin(p)+.16*sin(2*p));
      return wave*(.8+.2*sin(p*.5)) + .035*(1-cos(2.53*p))*(1-wave);
    }
    function angle(far,back) {
      const lag=(far ? .056 : 0)+(back ? .113 : 0);
      const beat=flap(t-lag);
      return (far ? .536 : .207)+beat*(back ? .398 : .453)+.014*sin(3*t+lag*3);
    }
    const roll=.17+.016*sin(2.05*t)+.01*sin(.92*t);
    ctx.save();
    ctx.translate(x,y);
    ctx.scale(width/932,width/932);
    const centerX=250*(cos(angle(false,false))-cos(angle(true,false)))+50;
    ctx.translate(-centerX,2*sin(2.2*t)-4*flap(t));
    ctx.rotate(roll);
    ctx.imageSmoothingEnabled=true;
    function wing(far,back) {
      const a=angle(far,back);
      const piece=cache[back ? 'hind' : 'fore'][far ? 0 : 1];
      const lift=sin(a);
      const sweep=(far ? .024 : .052)-.14*lift;
      const hinge=far ? -1 : 1;
      ctx.save();
      ctx.transform(hinge*cos(a),sweep,hinge*(back ? -.011 : .007)*lift,far ? .864 : .904,0,0);
      ctx.globalAlpha=alpha*(far ? .935 : 1);
      ctx.drawImage(piece.el,...piece.box);
      ctx.clip(piece.outline);
      const s=sin(t*1.52+(back ? 1.64 : 0)+(far ? -.65 : .62));
      const cx=(back ? 156 : 287)+(back ? 77 : 136)*s+40*lift;
      const cy=(back ? 136 : -142)+(back ? 65 : -65)*s;
      glow(ctx,cx,cy,back ? 123 : 162,alpha*(.085+.135*lift));
      for(const [px,py,r,phase] of piece.stars) {
        const spark=pow(max(0,sin(t*2.6+phase+.016*px)),7);
        if (spark<.08) continue;
        const light=alpha*spark*(.3+.7*peak(px,cx,153));
        glow(ctx,px,py,r*5.7,.69*light);
        dot(ctx,px,py,1.35*r,light);
      }
      ctx.restore();
    }
    wing(true,true); wing(false,true);
    wing(true,false); wing(false,false);
    antennae(ctx,t,alpha);
    ctx.globalAlpha=alpha;
    ctx.drawImage(cache.body.el,...cache.body.box);
    ctx.restore();
  }
  window.drawButterfly=drawButterfly;
})();
