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
void main(){
    vec3 n=normalize(norm),v=normalize(eye-worldPos);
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
    c*=exposure;
    finalColor=vec4(c,1.-fade);
}
