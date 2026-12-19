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
    float shadow = (.099+.09*night)*exp(-drop*.27)
                 * (1.-smoothstep(8.,11.,-distanceToEdge));
    vec4 color = vec4(vec3(.018,.050,.110)*shadow,shadow);
    if (coverage > 0.) {
        vec2 uv = region.xy + (px / extent + .5) * region.zw;
        vec2 d = region.zw / extent * (3.5 + 4.0 * frosting);
        // Diffuse the existing backdrop. Keep the edge matte at every hover angle.
        vec3 blurred = texture(backdrop,uv).rgb * .20;
        blurred += .10 * (texture(backdrop,uv+vec2(d.x,0.)).rgb
                        + texture(backdrop,uv-vec2(d.x,0.)).rgb
                        + texture(backdrop,uv+vec2(0.,d.y)).rgb
                        + texture(backdrop,uv-vec2(0.,d.y)).rgb
                        + texture(backdrop,uv+d).rgb + texture(backdrop,uv-d).rgb
                        + texture(backdrop,uv+vec2(-d.x,d.y)).rgb
                        + texture(backdrop,uv+vec2(d.x,-d.y)).rgb);
        vec3 tint = mix(vec3(1.),vec3(.192,.232,.322),night);
        vec3 body = mix(blurred,tint,.35+.28*frosting+.075*pressure);
        vec3 rim = mix(vec3(.67,.72,.82),vec3(.48,.55,.67),night);
        float edge = 1.-smoothstep(.1,1.45,distanceToEdge);
        body = mix(body,rim,edge*.46);
        color = mix(color,vec4(body,1.),coverage);
    }
    fragColor = color * qt_Opacity;
}
