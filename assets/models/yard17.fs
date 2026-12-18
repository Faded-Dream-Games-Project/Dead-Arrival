#version 330

in vec2 uv;
in vec3 crystalPos;
uniform float ice;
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
    vec3 color=surface*light*colDiffuse.rgb;
    if (ice>0.) {
        vec2 st=(crystalPos.xy+crystalPos.z*vec2(.65,-.42))*11.;
        st+=.041*sin(st.yx*12.);
        float nearest=8., second=8.;
        for(int i=-1;i<=1;i++) for(int j=-1;j<=1;j++){
            vec2 id=floor(st)+vec2(i,j);
            vec2 pt=fract(sin(vec2(dot(id,vec2(17.,139.)),dot(id,vec2(233.,77.))))*9653.);
            vec2 d=id+pt-st;
            float r=dot(d,d);
            second=min(second,max(nearest,r));
            nearest=min(nearest,r);
        }
        vec3 shell=vec3(.093,.54,.97)*(.61+light*.61);
        shell+=vec3(.44,.55,.57)*(1.-smoothstep(.0,.061,second-nearest));
        color=mix(color,shell*(.69+surface.g*.75),ice*.92);
    }
    finalColor = vec4(color,colDiffuse.a);
}
