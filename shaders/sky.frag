#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec4 baseColor;
    vec2 extent;
    vec2 gaze;
    float emphasis;
    float proximity;
    float axisY;
    float clockTime;
    float night;
};

float randomCell(vec2 cell) {
    vec3 h = fract(cell.xyx * vec3(.1073, .1137, .0967));
    h += dot(h,h.yzx + 19.19);
    return fract((h.x+h.y)*h.z);
}

// A narrow, rounded 0 and a flagged 1. Both share a seven-pixel cap height.
float digit(vec2 p, float bit) {
    float oval = abs(length(vec2(p.x,p.y*.64))-1.98);
    float stem = max(abs(p.x-.32),abs(p.y)-3.);
    float flag = max(abs(p.x+p.y+2.72)*.707,max(abs(p.x+.47)-.8,abs(p.y+2.22)-.77));
    float foot = max(abs(p.x)-1.48,abs(p.y-3.));
    return 1.-smoothstep(.12,1.,mix(oval,min(stem,min(flag,foot)),bit));
}

// Different speeds per line, with stable character identity as it travels.
// Trace one nearest strand per pixel regardless of the size of the window.
float inputField(float x, float y, float s, float t) {
    float rows = clamp(floor(extent.y/36.),12.,30.);
    float spread = smoothstep(.06,1.15,s);
    float pitch = mix(1.2,.425*extent.y/rows,spread);
    float centre = (.5*extent.y-axisY)*s*s
                 - extent.y*.031*sin(6.*s+t*.26)*s;
    float q = (y-centre)/pitch;
    float lane = floor(q+.5);
    float v = abs(lane)/rows;
    float a = randomCell(vec2(lane,21.));
    float distance = y-centre-lane*pitch;
    float track = (x - t*(17.+19.*a))/14.+a*97.;
    float n = randomCell(vec2(floor(track),lane));
    float intensity = .56+.44*cos(track*.23+lane*1.74);
    float visible = (1.-smoothstep(.74,1.08,v))*(.65+.35*a);
    float show = smoothstep(8.,12.,pitch);
    // Sample the baseline at the centre of the glyph, keeping it upright
    // even where the path slopes steeply towards the centre.
    float face = 0.;
    if (show > 0. && visible > 0.) {
        float dx = (fract(track)-.5)*14.;
        float sx = s+dx*2./extent.x;
        float py = mix(1.2,.425*extent.y/rows,smoothstep(.06,1.15,sx));
        float lineY = (.5*extent.y-axisY)*sx*sx
                    - extent.y*.031*sin(6.*sx+t*.26)*sx + lane*py;
        face = digit(vec2(dx,y-lineY),step(.5,n));
    }
    float packet = (.19+.63*n)*(.58+.42*intensity);
    // The digits dissipate into the fine lines, leaving space around the mark.
    float line = 1.-smoothstep(.0,1.,abs(distance));
    float stroke = (.12+.28*intensity)*line*(1.-smoothstep(3.,12.,pitch));
    return visible*(face*show*packet+stroke);
}

// A twist in a bundle of fine, translucent fibres. Sampling one curve for
// each face of the twist avoids a loop over every strand.
float film(float y, float a, float b, float count, float travel) {
    float width = max(abs(b-a),1.);
    float v = abs(y-.5*(a+b))/width;
    float across = (y-a)/(b>=a ? width : -width);
    float edge = abs(y-a);
    float pitch = width/count;
    float f = abs(fract(across*count+.5)-.5)*pitch;
    float fade = 1.-smoothstep(.47,.51,v);
    float ridge = exp(-edge*.42);
    float line = (1.-smoothstep(.0,1.1,f))*smoothstep(1.5,4.,pitch);
    float pulse = .65+.35*sin(travel+across*6.);
    float veil = exp(-max(0.,across)*3.);
    return fade*(.075+.16*veil+line*(.15+.38*veil))*pulse
         + ridge*.52 + .073*exp(-edge*.06);
}

void main() {
    vec2 uv = qt_TexCoord0;
    vec2 p = uv*extent-vec2(extent.x*.5,axisY);
    vec3 base = baseColor.rgb;
    if (emphasis <= .001) {
        fragColor = vec4(base,1.)*qt_Opacity;
        return;
    }
    float s = abs(uv.x-.5)*2.;
    float t = clockTime;
    vec2 delta = (uv-gaze)*extent;
    float focus = proximity*exp(-dot(delta,delta)/32000.);
    float y = p.y-smoothstep(28.,180.,abs(p.x))*
        (delta.y*.29*focus+proximity*(gaze.y-.5)*18.);
    float h = extent.y;
    float value;
    if (p.x < 0.) {
        value = inputField(p.x,y,s,t);
    } else {
        float k = s*h;
        float bend = .022*sin(t*.34+s*3.);
        float a = k*(.140*sin(5.25*s-.42)+bend);
        float b = k*(.149*sin(5.25*s+2.2)+bend);
        float c = k*(.188*sin(4.7*s+3.44)-bend*.68);
        value = .79*film(y,a,b,25.,s*7.-t*.55)
              + .64*film(y,b,c,21.,s*8.-t*.48)
              + .45*film(y,c,a,32.,s*5.-t*.73);
        value *= .97-.3*s;
    }
    float top = smoothstep(54.,116.,uv.y*h);
    float bottom = smoothstep(22.,100.,(1.-uv.y)*h);
    float density = clamp(value*(.91+.37*focus)*top*bottom,0.,.95);
    vec3 ink = vec3(night);
    fragColor = vec4(mix(base,ink,density*emphasis),1.)*qt_Opacity;
}
