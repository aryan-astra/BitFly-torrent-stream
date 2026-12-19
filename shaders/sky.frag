#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec4 baseColor;
    vec4 startColor;
    vec4 endColor;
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

// An outlined zero or a one with a short terminal. The footprint stays
// upright and constant even as the spacing between the paths narrows.
float digit(vec2 q, float bit) {
    vec2 edge = abs(q) - vec2(.75,2.25);
    float oval = abs(length(max(edge,0.)) + min(max(edge.x,edge.y),0.) - 1.1);
    float stem = max(abs(q.x-.3),abs(q.y)-3.);
    float lead = max(abs(q.x+q.y+2.6)*.7,max(abs(q.x+.45)-.72,abs(q.y+2.1)-.95));
    float foot = max(abs(q.x)-1.4,abs(q.y-3.));
    float shape = mix(oval,min(stem,min(lead,foot)),bit);
    return 1.-smoothstep(.17,.97,shape);
}

void main() {
    vec2 uv = qt_TexCoord0;
    vec2 p = uv*extent-vec2(extent.x*.5,axisY);
    float side = abs(uv.x-.5)*2.;
    float t = clockTime;
    vec2 fromMouse = (uv-gaze)*extent;
    float mouse = proximity*exp(-dot(fromMouse,fromMouse)/40000.);
    float deflection = smoothstep(25.,180.,abs(p.x));
    float dy = deflection*(fromMouse.y*.25*mouse+proximity*(gaze.y-.5)*20.);
    float y = p.y - dy;
    vec3 tone = mix(startColor.rgb,endColor.rgb,uv.x);
    vec3 base = baseColor.rgb;
    float halo = exp(-abs(y)*.006) * (.043+.079*emphasis) * side;
    base = mix(base,tone,halo+.023*mouse);
    if (emphasis <= .001 || abs(y)>extent.y*.47) {
        fragColor = vec4(base,1.)*qt_Opacity;
        return;
    }

    vec3 col = base;
    float scale = clamp(extent.y/720.,.74,1.38);
    if (p.x < 0.) {
        // Fifteen curved paths meet at the original mark. The nearest lane
        // is determined analytically, so there is no per-pixel lane loop.
        float focus = smoothstep(.0,1.1,side);
        float gap = (3.6 + 22.*focus)*scale;
        float sway = side*scale*(23.*sin(side*5.7+t*.46)+9.*cos(side*9.-t*.53));
        float row = floor((y-sway)/gap+.5);
        float offset = y-sway-row*gap;
        float speed = 28.+randomCell(vec2(row,3.))*34.;
        float track = (p.x-t*speed)/12.+row*.71;
        float n = randomCell(vec2(floor(track),row));
        vec2 q = vec2((fract(track)-.5)*12.,offset);
        float amount = (1.-smoothstep(4.8,8.1,abs(row)))*smoothstep(3.,9.,gap);
        float band = 1.-smoothstep(.01,1.4,abs(offset));
        float bit = digit(q,step(.52,n));
        float wave = .5+.5*cos(track*.35-row*1.37);
        vec3 warm = mix(startColor.rgb,endColor.rgb,.5+.46*sin(row*2.14));
        vec3 white = mix(vec3(1.),vec3(.99,1.,.93),night);
        vec3 ink = mix(warm,white,night*(.28+.66*wave));
        float path = (.095+.19*wave)*band+.14*exp(-abs(offset)*.55);
        float weight = (1.-smoothstep(5.3,7.6,abs(row)));
        col = mix(col,warm,weight*path*(1.-.72*amount));
        col = mix(col,ink,amount*bit*(.40+.35*n+.24*wave));
        col = mix(col,white,.32*weight*band*(1.-amount));
    } else {
        // A single luminous core with fine, moving filaments in its edges.
        float bend = side*scale*(13.*sin(side*5.4-t*.65)+10.*sin(side*2.+t*.51));
        float radius = (7.5+5.0*side+1.45*sin(side*7.-t*1.1))*scale;
        float distanceToAxis = (y-bend)/radius;
        float d = abs(distanceToAxis);
        float filament = .5+.5*sin(d*19.+side*18.-t*3.5+2.*sin(side*9.-t));
        float pulse = .5+.5*cos(24.*side-t*4.+distanceToAxis*3.);
        vec3 gold = mix(vec3(.83,.49,.08),vec3(1.,.72,.27),night);
        vec3 leaf = mix(vec3(.32,.56,.12),vec3(.69,.93,.53),night);
        vec3 edge = mix(gold,leaf,smoothstep(-1.2,1.2,distanceToAxis+.55*sin(side*7.-t*.43)));
        float haze = exp(-d*.5)*(.46+.15*night);
        col = mix(col,edge,haze);
        float streak = exp(-abs(d-1.)*3.)*(.35+.24*filament+.17*pulse);
        col = mix(col,edge,streak);
        float core = 1.-smoothstep(.48+.11*filament,1.05,d);
        col = mix(col,vec3(1.,1.,.985),core);
        col += vec3(.18,.14,.08)*exp(-abs(d-1.15)*7.)*filament;
    }
    float centre = exp(-length(p)*.018);
    col = mix(col,vec3(1.,.9,.57),centre*.35);
    fragColor = vec4(mix(base,col,emphasis),1.)*qt_Opacity;
}
