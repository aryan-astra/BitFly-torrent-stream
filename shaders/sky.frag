#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float night;
    float aspect;
    vec2 gaze;
};

float hash21(vec2 p) {
    vec3 n = fract(p.xyx * vec3(.1031,.103,.0973));
    n += dot(n,n.yzx+33.33);
    return fract((n.x+n.y)*n.z);
}

float ridge(float x, float layer) {
    return 0.82 + layer * 0.060
        - 0.058 * cos(5.9*x + layer*0.72)
        + 0.018 * sin(15.*x + layer*2.2)
        + 0.009 * sin(34.*x + layer*1.2)
        + 0.002 * cos(79.*x + layer);
}

void main() {
    vec2 uv = qt_TexCoord0;
    vec2 scale = vec2(aspect, 1.);
    vec2 shift = gaze - 0.5;
    vec2 sun = vec2(0.811, 0.362) + shift * vec2(.17,.20);
    vec2 ray = (uv-sun)*scale;
    float r = length(ray);
    float y = smoothstep(-.12,.93,uv.y);
    vec3 day = mix(vec3(.596,.792,.933),vec3(.976,.974,.939),y);
    day = mix(day, vec3(.996,.849,.716), smoothstep(.51,.93,uv.y)*.75);
    vec3 dusk = mix(vec3(.037,.075,.150),vec3(.125,.225,.345),y);
    dusk += vec3(.119,.055,.062)*smoothstep(.55,.9,uv.y);
    vec3 sky = mix(day,dusk,night);

    // Long streaks of light follow the same vanishing point as the sun.
    float air = uv.y + shift.y * .024 + .032 * cos(uv.x * 4.3 - shift.x*.28);
    float streak = exp(-48.*abs(air-.52))*smoothstep(.45,.98,uv.x)
                 + exp(-92.*abs(air-.572))*smoothstep(.62,.97,uv.x)
                 + exp(-50.*abs(air-.375))*(1.-smoothstep(.02,.42,uv.x));
    sky += mix(vec3(.107,.079,.064),vec3(.018,.021,.034),night)*streak;
    sky += mix(vec3(.26,.123,.036), vec3(.07,.115,.178),night)*exp(-r*4.6);
    sky += mix(vec3(.12,.12,.079), vec3(.075,.082,.124),night)*exp(-r*16.);
    if (night > .5) {
        vec2 p = (uv - shift*.016)*scale*22.;
        vec2 cell = floor(p);
        vec2 dotPos = vec2(hash21(cell+7.), hash21(cell+40.))*.84+.08;
        float star = (1.-smoothstep(.004,.044,length(fract(p)-dotPos)))
            * smoothstep(.68,1.,hash21(cell)) * (1.-smoothstep(.38,.82,uv.y));
        sky += vec3(.83,.91,1.)*star*.85;
    }
    float disk = 1.-smoothstep(.038,.041,r);
    if (night > .5) disk *= smoothstep(.032,.035,length(ray-vec2(.016,-.012)));
    sky = mix(sky, mix(vec3(1.,.997,.936),vec3(.953,.968,1.),night),disk*.96);

    // Layered distant ridges. Low contrast keeps controls legible over the horizon.
    if (uv.y > .69) {
        for (int i = 0; i < 4; ++i) {
            float layer = float(i);
            float x = uv.x + shift.x * (.013 + .015 * layer);
            float h = ridge(x,layer) - shift.y*(.005 + layer*.007);
            float fog = smoothstep(h-.002,h+.003,uv.y);
            vec3 rock = mix(vec3(.713,.796,.85)-layer*vec3(.092,.065,.040),
                            vec3(.109,.170,.262)-layer*vec3(.026,.04,.055),night);
            sky = mix(sky,rock,fog*mix(.50,.65,night));
        }
    }
    sky += (hash21(floor(uv*vec2(1180.,780.)))-.5)/250.;
    fragColor = vec4(sky,1.) * qt_Opacity;
}
