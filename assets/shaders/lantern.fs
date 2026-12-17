#version 330
// Deferred headlamp. The eye and beam share an origin, so the first
// visible surface on each ray also occludes all light behind it.
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0, depthMap;
uniform vec4 lens;       // aspect, tan(fov/2), near, far
uniform vec3 lamp;       // night mix, charge, shake displacement

void main()
{
    vec2 uv=fragTexCoord;
    vec3 surface=texture(texture0,uv).rgb;
    float z=texture(depthMap,uv).r;
    float depth=lens.z*lens.w/(lens.w-z*(lens.w-lens.z));
    vec2 xy=(uv*2.-1.)*vec2(lens.x,1.)*lens.y;
    vec3 point=vec3(xy,-1.)*depth;
    float d=length(point);
    vec3 normal=cross(dFdx(point),dFdy(point));
    float face=abs(dot(point/d,normal/max(length(normal),.0000001)));
    float a=length(xy+vec2(lamp.z,.012));
    float spot=1.-smoothstep(.085,.325,a);
    float spill=1.-smoothstep(.17,.55,a);
    float lensRing=.075*exp(-abs(a-.302)*115.);
    float beam=(1.34*spot+.58*spill+lensRing)*(.5+.5*face);
    beam*=lamp.y/(1.+.009*d*d)*(1.-smoothstep(17.,29.,d));
    vec3 ambient=surface*vec3(.107,.155,.209)+vec3(.007,.012,.02);
    // Keep lit signs and the moon just visible beyond the pool of light.
    float source=smoothstep(.86,1.,max(surface.r,max(surface.g,surface.b)));
    ambient+=surface*source*.30;
    vec3 lit=surface*beam*vec3(1.11,1.025,.91);
    vec3 night=ambient+lit/(1.+.34*lit);
    night*=1.-.25*smoothstep(.50,1.6,length(xy));
    finalColor=vec4(mix(surface,night,lamp.x),1);
}
