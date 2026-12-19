#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec4 baseColor;
    vec4 signalColor;
    vec4 coreColor;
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
    // Lift the faint end of the blue range before glyph antialiasing.
    packet = mix(.45+.62*packet,packet,night);
    // The digits dissipate into the fine lines, leaving space around the mark.
    float line = 1.-smoothstep(.0,1.,abs(distance));
    float stroke = (.12+.28*intensity+.19*(1.-night))*line*(1.-smoothstep(3.,12.,pitch));
    return visible*(face*show*packet+stroke);
}

// The core brightens toward the axis without changing the beam width.
vec3 beam(float y, float focus) {
    float radius = clamp(extent.y / 175., 3., 5.);
    float d = abs(y)-radius;
    float glow = max(0.,d);
    float rim = .48*exp(-glow*.42)+.21*exp(-glow*.069);
    vec3 halo = mix(baseColor.rgb,signalColor.rgb,rim*(.72+.28*night+.18*focus));
    vec3 core = mix(signalColor.rgb,coreColor.rgb,max(0.,1.-abs(y)/radius));
    return mix(halo,core,1.-smoothstep(-.65,.65,d));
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
    vec3 color;
    if (p.x >= 0.) {
        color = beam(p.y,focus);
    } else {
        float y = p.y-smoothstep(28.,180.,abs(p.x))*
            (delta.y*.29*focus+proximity*(gaze.y-.5)*18.);
        float value = inputField(p.x,y,s,t);
        float top = smoothstep(54.,116.,uv.y*extent.y);
        float bottom = smoothstep(22.,100.,(1.-uv.y)*extent.y);
        float density = clamp(value*(.91+.37*focus)*top*bottom,0.,.95);
        color = mix(base,signalColor.rgb,density);
    }
    fragColor = vec4(mix(base,color,emphasis),1.)*qt_Opacity;
}
