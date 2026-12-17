#version 330

in vec2 uv;
in vec3 light;
uniform sampler2D texture0;
uniform vec4 colDiffuse;
uniform int workwear;
out vec4 finalColor;

void main()
{
    vec3 surface = texture(texture0, uv).rgb;
    // Remap the cool fabric range while preserving skin, grime and trim.
    float mask = smoothstep(.02,.092,min(surface.g,surface.b)-surface.r);
    vec3 dye = vec3(1.);
    if (workwear==1) dye=vec3(1.33,.63,.36);
    if (workwear==2) dye=vec3(.39,.46,.54);
    if (workwear==3) dye=vec3(1.16,1.18,.71);
    if (workwear!=0) surface=mix(surface,dye*surface.g,mask);
    finalColor = vec4(surface*light*colDiffuse.rgb, 1.0);
}
