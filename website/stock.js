/* Curve the two sides of the negative. Keep the gate as a native image so
   the first video frame can take its place without a texture readback. */
(() => {
  'use strict';
  const vertex = `#version 300 es
    uniform vec2 viewport, gate, rotation, pointer;
    uniform float pitch, index, settle, lift;
    out vec2 uv;
    out float exposure;
    void main(){
      // A strip of 48 quads, measured from the nearest
      // edge of the gate. Slope and depth are both zero at the seam.
      float side = sign(index);
      float u = float(gl_VertexID / 2) / 48.;
      float v = float(gl_VertexID % 2);
      float s = abs(index)-1. + u;
      float bend = 1. - exp(-1.1*s*s);
      float depth = 1.-settle;
      float curve = sin(min(3.1, s*1.10));
      float arc = curve*curve;
      float norm = depth * (0.255 + side*pointer.x*.055);
      float high = 1.-norm*bend;
      float run = s - norm*(s - 0.83*tanh(1.2*s));
      float crest = .146 + pointer.y*.046 - side*.081;
      float yy = -depth * (crest*arc + .050*bend)
                 + lift*(.20*side-.1)*bend;
      float xx = side * (.5 + run);
      vec2 point = vec2(xx, yy + (v-.5)*high*632./984.) * pitch;
      point.x -= side * .45;
      vec2 scene = gate + mat2(rotation.x, rotation.y, -rotation.y, rotation.x) * point;
      gl_Position = vec4(scene/viewport*vec2(2.,-2.) + vec2(-1.,1.),0.,1.);
      uv = vec2(side < 0. ? 1.-u : u,v);
      exposure = depth * (1.-high + .06*arc);
    }`;
  const fragment = `#version 300 es
    precision highp float;
    uniform sampler2D still;
    in vec2 uv;
    in float exposure;
    out vec4 color;
    void main(){
      vec2 p = uv*vec2(984.,632.);
      vec2 src = (p-vec2(12.,46.))/vec2(960.,540.);
      vec3 ink = vec3(17.,16.,14.) / 255.;
      vec3 sampleColor = texture(still,src).rgb;
      float edge = min(p.y,632.-p.y);
      float cut = min(edge-46.,min(p.x,984.-p.x)-12.);
      vec3 print = mix(ink,sampleColor,clamp(.5+cut/max(fwidth(cut),.02),0.,1.));
      // Match the rounded, punched holes of the central print.
      vec2 hole = abs(vec2(mod(p.x,41.),edge)-vec2(20.5,22.))-vec2(10.5,8.);
      float dist = length(max(hole,0.))-3.;
      float alpha = clamp(.5+dist/max(fwidth(dist),.01),0.,1.);
      alpha *= clamp(edge/max(fwidth(edge),.01),0.,1.);
      print *= 1.-exposure*.87;
      color = vec4(print * alpha,alpha);
    }`;

  window.curvedStock = (reel, items, wake) => {
    const canvas = document.createElement('canvas');
    let gl;
    const fallBack = () => {
      reel.classList.remove('curved');
      canvas.remove();
      wake();
    };
    const images = [...items].filter(([n]) => n).map(([n,cell]) => [n,cell.querySelector('img')]);
    const compile = (type,source) => {
      const shader = gl.createShader(type);
      gl.shaderSource(shader, source);
      gl.compileShader(shader);
      return shader;
    };
    async function prepare() {
      await Promise.all(images.map(([,img]) => img.decode()));
      gl = canvas.getContext('webgl2', {
        depth:false, antialias:false, powerPreference:'low-power', failIfMajorPerformanceCaveat:true
      });
      if (!gl) return;
      const program = gl.createProgram();
      const vert = compile(gl.VERTEX_SHADER,vertex);
      const frag = compile(gl.FRAGMENT_SHADER,fragment);
      gl.attachShader(program,vert);
      gl.attachShader(program,frag);
      gl.linkProgram(program);
      gl.deleteShader(vert);
      gl.deleteShader(frag);
      if (!gl.getProgramParameter(program,gl.LINK_STATUS)) return;
      gl.useProgram(program);
      const uniforms = Object.fromEntries(['viewport','gate','rotation','pointer','pitch','index','settle','lift']
        .map(key => [key,gl.getUniformLocation(program,key)]));
      const tex = images.map(([n, img]) => {
        const texture = gl.createTexture();
        gl.bindTexture(gl.TEXTURE_2D,texture);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
        gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
        gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA,gl.RGBA,gl.UNSIGNED_BYTE,img);
        gl.generateMipmap(gl.TEXTURE_2D);
        return [n,texture];
      });
      if (gl.getError() !== gl.NO_ERROR) return;
      canvas.setAttribute('aria-hidden','true');
      canvas.addEventListener('webglcontextlost', () => { draw = null; fallBack(); },{once:true});
      reel.prepend(canvas);
      draw = (w,h,cx,cy,angle,pitch,amount,lift,mx,my) => {
        // Stay within two million drawing pixels even on HiDPI displays.
        const dpr = Math.min(devicePixelRatio || 1, 2, Math.sqrt(2e6 / (w * h)));
        const cw = Math.round(w * dpr), ch = Math.round(h * dpr);
        if (canvas.width !== cw || canvas.height !== ch) {
          canvas.width = cw;
          canvas.height = ch;
          gl.viewport(0,0,cw,ch);
        }
        const theta = angle * Math.PI / 180;
        gl.clear(gl.COLOR_BUFFER_BIT);
        gl.uniform2f(uniforms.viewport,w,h);
        gl.uniform2f(uniforms.gate,cx,cy);
        gl.uniform2f(uniforms.rotation,Math.cos(theta),Math.sin(theta));
        gl.uniform2f(uniforms.pointer,mx,my);
        gl.uniform1f(uniforms.pitch,pitch);
        gl.uniform1f(uniforms.settle,amount);
        gl.uniform1f(uniforms.lift,lift);
        for (const [n,texture] of tex) {
          const edge = n < 0 ? cx : w-cx;
          if ((Math.abs(n) - .5) * pitch * .63 > edge + .20*pitch) continue;
          gl.bindTexture(gl.TEXTURE_2D,texture);
          gl.uniform1f(uniforms.index,n);
          gl.drawArrays(gl.TRIANGLE_STRIP,0,98);
        }
        reel.classList.add('curved');
        return true;
      };
      wake();
    }
    let draw;
    prepare().catch(fallBack);
    return (...args) => draw?.(...args);
  };
})();
