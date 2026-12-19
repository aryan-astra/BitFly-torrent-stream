#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float night;
    float pressure;
    float frosting;
    vec2 extent;
    vec2 pointer;
    vec4 region;
};
layout(binding = 1) uniform sampler2D backdrop;

void main() {
    // The effect includes a twelve-point skirt for its contact shadow.
    vec2 px = (qt_TexCoord0 - .5) * (extent + 24.);
    float radius = extent.y * .5;
    float inset = max(0., extent.x * .5 - radius);
    vec2 cap = vec2(px.x - clamp(px.x,-inset,inset),px.y);
    float distanceToEdge = radius - length(cap);
    float aa = max(.42, fwidth(distanceToEdge)*.72);
    float coverage = smoothstep(-aa,aa,distanceToEdge);
    float drop = max(length(cap-vec2(0.,3.))-radius,0.);
    float shadow = (.16+.07*night)*exp(-drop*.32)
                 * (1.-smoothstep(8.,11.,-distanceToEdge));
    vec4 color = vec4(vec3(.018,.050,.110)*shadow,shadow);
    if (coverage > 0.) {
        vec2 normal = cap / max(.01,length(cap));
        float t = clamp(distanceToEdge / radius,0.,1.);
        float rim = 1. - smoothstep(0.,.64,t);
        float bend = (1.-sqrt(max(.0,1.-rim*rim*.98)))*radius*(1.25+.30*pressure);
        vec2 local = (px-normal*bend)*.98/extent + .5;
        vec2 uv = region.xy + local * region.zw;
        vec2 stepUV = (region.zw/extent) * (2.5 + 3.8 * frosting);
        // Five taps of the same bounded, shared sky texture. No screen readback.
        vec3 refracted = texture(backdrop,uv).rgb * .34;
        refracted += .165*(texture(backdrop,uv+stepUV).rgb + texture(backdrop,uv-stepUV).rgb
            + texture(backdrop,uv+vec2(stepUV.x,-stepUV.y)).rgb
            + texture(backdrop,uv+vec2(-stepUV.x,stepUV.y)).rgb);
        vec2 light = normalize(vec2(.4,-1.) + (pointer-.5)*vec2(2.7,1.1));
        float spec = pow(abs(dot(normal,light)),6.);
        float edge = 1. - smoothstep(.25,1.65,distanceToEdge);
        float glint = exp(-length((uv-pointer)*vec2(5.,8.)));
        vec3 tint = mix(vec3(.998,.999,1.),vec3(.074,.110,.172),night);
        vec3 body = mix(refracted,tint,clamp(.29+frosting*.43+night*.03,0.,1.));
        body += vec3(.065,.072,.084)*(.6-local.y)*(.78 + .22*rim);
        body += vec3(.05,.065,.09)*(1.+pressure)*glint;
        body -= vec3(.14,.115,.08)*rim*(1.-edge)*(.35+.4*max(0.,normal.y));
        body += vec3(.12,.126,.14)*rim*spec;
        body = mix(body,vec3(.985,.994,1.),edge*(.27+.45*spec+.17*glint));
        color = mix(color,vec4(body,1.),coverage);
    }
    fragColor = color * qt_Opacity;
}
