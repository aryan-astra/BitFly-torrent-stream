#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float night;
    float aspect;
    vec2 gaze;
    float emphasis;
    float proximity;
    float rows;
};

void main() {
    vec2 uv = qt_TexCoord0;
    vec2 delta = (uv - gaze) * vec2(aspect,1.);
    float pull = proximity * exp(-dot(delta,delta)*28.);
    // Displace the sampling grid, so the actual points follow the cursor.
    vec2 p = uv - (uv - gaze)*(.32*pull) + (gaze-.5)*vec2(.026,.043);
    float crest = sin(7.2*p.x + 1.75);
    float y = .627 - .137*crest - .044*cos(12.*p.x-1.3);
    float spread = .164 + .087*cos(10.*p.x-.95);
    float v = (p.y-y)/spread;
    float band = 1.-smoothstep(.06,1.08,abs(v));
    float wings = smoothstep(.12,.48,abs(uv.x-.5));
    float clear = 1.-smoothstep(.09,.34,abs(uv.y-.484));
    float ink = (1.-.96*clear*(1.-wings))*(.23+.77*emphasis);

    // Draw a curved sheet of points with circular, antialiased profiles.
    float x = p.x * aspect * rows;
    float u = x + v * 3.2 + 1.7*sin(4.5*p.x+1.1*v);
    float row = v * 14. + .5;
    vec2 cell = vec2(u,row);
    vec2 residual = fract(cell)-.5;
    vec2 dx = dFdx(cell);
    vec2 dy = dFdy(cell);
    float determinant = max(.00001, abs(dx.x*dy.y-dx.y*dy.x));
    vec2 pixel = vec2(dot(residual,vec2(dy.y,-dy.x)), dot(residual,vec2(-dx.y,dx.x)))/determinant;
    float dotRadius = min(.32*inversesqrt(determinant),.54+1.34*band+.76*pull);
    float point = 1.-smoothstep(dotRadius-.53,dotRadius+.53,length(pixel));
    float tint = smoothstep(.05,.98,uv.x+.17*v);
    vec3 pigment = mix(vec3(.28,.29,.76),vec3(.00,.47,.73),tint);
    pigment = mix(pigment,mix(vec3(.59,.55,1.),vec3(.25,.86,.98),tint),night);
    vec3 base = mix(vec3(.957,.968,.992),vec3(.060,.075,.116),night);
    float haze = (.055+.095*emphasis)*wings*exp(-v*v*.73);
    base = mix(base,pigment,haze+.052*pull);
    float weight = point*band*ink*(.46+.36*wings+.16*pull);
    fragColor = vec4(mix(base,pigment,weight),1.)*qt_Opacity;
}
