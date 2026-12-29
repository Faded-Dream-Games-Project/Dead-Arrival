#version 330
in vec3 localPos,worldPos,norm,paint;
uniform vec3 eye, enamel;
uniform float exposure, fade;
out vec4 finalColor;
float hash(vec3 p){
    p=fract(p*vec3(.1031,.103,.0973));
    p+=dot(p,p.yzx+33.33);
    return fract((p.x+p.y)*p.z);
}
float noise(vec3 p){
    vec3 i=floor(p),u=fract(p);
    u=u*u*(3.-2.*u);
    return mix(mix(mix(hash(i),hash(i+vec3(1,0,0)),u.x),
                   mix(hash(i+vec3(0,1,0)),hash(i+vec3(1,1,0)),u.x),u.y),
               mix(mix(hash(i+vec3(0,0,1)),hash(i+vec3(1,0,1)),u.x),
                   mix(hash(i+vec3(0,1,1)),hash(i+1.),u.x),u.y),u.z);
}
in vec2 surface;
uniform int handPass;
// The armory glTFs carry Blender-baked cavity light and a finish index.
// All textures are in object space so the grain follows moving parts.
vec3 finishMaterial(vec3 n,vec3 v,vec3 p,float cavity,int id){
    vec3 sun=normalize(vec3(-.44,.78,.47));
    vec3 fill=normalize(vec3(.71,.47,-.6));
    float ndv=clamp(dot(n,v),0.,1.);
    float fresnel=pow(1.-ndv,4.);
    float sky=clamp(.53+.45*n.y,.08,1.);
    vec3 ambient=mix(vec3(.29,.235,.20),vec3(.62,.73,.85),sky);
    float diffuse=max(0.,dot(n,sun));
    vec3 light=ambient+.76*vec3(1.,.86,.68)*diffuse+.55*vec3(.55,.74,1.)*max(dot(n,fill),0.);
    float grit=hash(floor(p*1640.));
    float worn=noise(p*37.)*.57+noise(p*170.)*.43;
    float rough=clamp(.24+.46*worn+.1*grit,0.,1.);
    vec3 r=reflect(-v,n);
    float strip=pow(max(0.,dot(r,normalize(vec3(-.79,.49,.35)))),22.);
    strip+=pow(max(0.,dot(r,normalize(vec3(.26,.64,-.75)))),44.);
    float horizon=smoothstep(.01,.20,r.y)-smoothstep(.21,.46,r.y);
    float rim=pow(1.-ndv,2.)*smoothstep(-.4,.84,r.y);
    vec3 reflection=vec3(.73,.86,1.)*(strip*.40+horizon*.22+rim*.28);
    reflection+=vec3(.94,.73,.5)*pow(max(0.,dot(r,normalize(vec3(-.8,-.4,-.54)))),19.)*.22;
    vec3 base=paint;
    if(id==6 || id==7){
        float weave=sin(p.x*2310.+p.z*890.)*sin(p.y*2220.-p.x*1050.);
        float relief=noise(p*520.);
        if(id==7){
            vec3 tint=handPass==1 ? vec3(1.13,.91,.72) : handPass==2 ? vec3(.55,.79,.92) :
                      handPass==3 ? vec3(.76,.91,.68) : handPass==4 ? vec3(.97,.65,.53) : vec3(.58,.68,.86);
            return tint*base*light*(.74+.28*relief+.06*weave+.18*grit)*cavity;
        }
        return (base*light*(.78+.31*relief+.22*grit)+reflection*(.12+.19*rough))*cavity;
    }
    if(id==4) return paint*1.14+vec3(.06)*strip;
    if(id==2){
        float warp=noise(p*vec3(33.,36.,7.))*.093+noise(p*vec3(77.,66.,13.))*.023;
        float fiber=noise(vec3(p.xy*580.,p.z*34.)+warp*32.);
        float growth=sin((p.y+.28*p.x+warp*.051)*980.);
        float vein=noise(vec3(96.*p.xy,p.z*18.)+warp*8.);
        float varnish=.68+.24*vein+.29*fiber+.061*growth+.08*grit;
        base*=vec3(.86,.82,.8)*varnish;
        return cavity*(base*light+reflection*.28+vec3(.032)*fresnel);
    }
    if(id==5) return (base*light+reflection*.38)*cavity;
    float brushed=noise(vec3(p.xy*1360.,p.z*51.));
    float scratches=smoothstep(.76,.91,noise(vec3(p.x*443.,p.y*772.+p.z*105.,p.z*44.)));
    float bright=smoothstep(.18,.61,paint.g);
    vec3 polish=id==3 ? vec3(1.,.72,.35) : vec3(.79,.88,1.);
    vec3 tint=id==3 ? vec3(.95,.88,.84) : vec3(.88,.9,.91);
    vec3 steel=base*tint*light*(.60+.28*worn+.23*brushed+.09*grit);
    steel+=polish*(.08*scratches+.018*grit+fresnel*.06);
    steel+=reflection*polish*(1.15-.62*rough)*(.68+bright*.57);
    return steel*cavity;
}
void main(){
    vec3 n=normalize(norm),v=normalize(eye-worldPos);
    if (surface.x>.01){
        finalColor=vec4(exposure*finishMaterial(n,v,localPos,surface.x,int(surface.y*10.+.5)),1.-fade);
        return;
    }
    vec3 l=normalize(vec3(-.44,.78,.47));
    vec3 back=normalize(vec3(.8,.45,-.58));
    float ndv=max(dot(n,v),0.);
    float edge=pow(1.-ndv,3.);
    vec3 p=localPos;
    float wear=noise(p*28.)*.47+noise(p*97.)*.33+noise(p*278.)*.2;
    float grain=hash(floor(p*720.));
    float scratch=smoothstep(.78,.93,noise(vec3(p.xy*375.,p.z*36.)));
    float metal=1.-smoothstep(.064,.135,abs(paint.r-paint.b));
    vec3 pigment=(paint.g>.9 && paint.r<.07 && paint.b<.09) ? enamel : paint;
    vec3 albedo=pigment*(.60+.68*wear+.12*grain);
    albedo+=scratch*(.016+.134*metal);
    float diffuse=max(dot(n,l),0.);
    float rim=max(dot(n,back),0.);
    float gloss=pow(max(dot(normalize(v+l),n),0.),25.+metal*39.);
    vec3 lum=vec3(.39,.45,.53)+diffuse*vec3(.97,.88,.72)+rim*vec3(.32,.54,.79);
    vec3 c=albedo*lum+(.09+.33*metal)*gloss;
    c+=vec3(.35,.52,.67)*edge*(.23+rim*.45);
    if(max(paint.b,paint.r)>.985) c=paint*1.18;
    if (handPass==1){
        // Worn canvas and leather need a broad sheen instead of polished metal.
        float weave=sin(2950.*p.x+673.*p.z)*sin(2640.*p.y-931.*p.x);
        c=mix(c,vec3(dot(c,vec3(.23,.66,.11))),.28)*(.67+.044*weave+.055*grain);
        c*=.93+.09*noise(p*96.);
    }
    c*=exposure;
    finalColor=vec4(c,1.-fade);
}
