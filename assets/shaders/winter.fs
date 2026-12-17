#version 330
in vec3 pos;
in vec3 norm;
in vec2 uv;
in vec3 tint;
uniform sampler2D texture0, contacts;
uniform vec3 eye;
uniform vec4 horizon, ambient;
uniform vec4 light[32], hue[32];
uniform int count,mode;
uniform float frost, lowerFloor;
out vec4 finalColor;

float hash(vec2 p) {
    vec3 a=fract(vec3(p.xyx)*vec3(.1031,.1030,.0973));
    a+=dot(a,a.yzx+33.33);
    return fract((a.x+a.y)*a.z);
}
float noise(vec2 p){
    vec2 i=floor(p),u=fract(p);
    u=u*u*(3.-2.*u);
    return mix(mix(hash(i),hash(i+vec2(1,0)),u.x),
               mix(hash(i+vec2(0,1)),hash(i+1.),u.x),u.y);
}
void main(){
    vec3 view=normalize(pos-eye);
    vec3 moon=normalize(vec3(.48,.44,-1.));
    vec3 mist=horizon.rgb+vec3(.115,.13,.14);
    if(mode==2){
        vec2 st=view.xz/max(.06,view.y+.16);
        float clouds=noise(st*1.9)*.54+noise(st*4.2)*.28+noise(st*11.)*.18;
        float d=distance(moon,view);
        vec3 c=mix(mist,horizon.rgb*.28,smoothstep(.0,.68,view.y));
        c+=vec3(.15,.16,.19)*(clouds-.5)*smoothstep(.0,.25,view.y);
        c+=vec3(.65,.76,.93)*(.2*exp(-d*5.)+.42*exp(-d*19.)+
               .79*(1.-smoothstep(.054,.056,d)))*clamp(1.34-clouds,.3,1.);
        finalColor=vec4(c,1);
        return;
    }
    vec3 n=normalize(norm);
    vec3 base=mode==0 ? texture(texture0,uv).rgb : tint;
    vec2 p=pos.xz+pos.y*vec2(.52,1.02);
    float dirt=noise(p*.85)*.7+noise(p*6.)*.3;
    float lit=dot(n,moon);
    vec3 lum=ambient.rgb*(.64+.31*n.y+.39*max(lit,0.));
    float spec=0.;
    for(int i=0;i<count;i++){
        vec3 delta=light[i].xyz-pos;
        float r=length(delta);
        float w=max(0.,1.-r/light[i].w);
        vec3 dir=delta/max(r,.001);
        float ndl=max(dot(dir,n),0.);
        lum+=hue[i].rgb*(w*w*(.37+ndl*2.35));
        spec+=pow(max(dot(reflect(-dir,n),-view),0.),25.)*w*w*ndl;
    }
    vec3 raw=base*lum*(.81+dirt*.34)+vec3(.15,.12,.08)*spec;
    if(frost>0. && n.y>.78 && pos.y>-.1)
        raw=mix(raw,lum*vec3(.75,.83,.88),.65*smoothstep(1.-.7*frost,1.18-.7*frost,dirt));
    vec2 ao=texture(contacts,pos.xz/160.+.5).rg;
    float floorY=pos.y < -1.6 ? lowerFloor : 0.;
    float contact=floorY<0. ? ao.g : ao.r;
    float height=abs(pos.y-floorY);
    raw*=1.-.49*contact*(1.-smoothstep(.085,.54,height));
    bool bulb=mode==1 && max(tint.r,tint.b)>.985;
    if (bulb) raw=base*1.22;
    float dist=length(pos-eye);
    float fog=1.-exp(-pow(max(dist-4.,0.)*.028,1.65));
    finalColor=vec4(mix(raw,mist,fog*(bulb?.67:1.)),1.);
}
