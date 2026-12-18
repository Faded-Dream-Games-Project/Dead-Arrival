#version 330
// Deferred headlamp. The eye and beam share an origin, so the first
// visible surface on each ray also occludes all light behind it.
in vec2 fragTexCoord;
out vec4 finalColor;
uniform sampler2D texture0, depthMap;
uniform vec3 storm;   // visibility radius in metres, blowing snow, clock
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
    float spot=1.-smoothstep(.078,.262,a);
    float spill=1.-smoothstep(.16,.42,a);
    float lensRing=.047*exp(-abs(a-.234)*130.)*(1.-smoothstep(.28,.35,a));
    float beam=(1.75*spot+.45*spill+lensRing)*(.5+.5*face);
    beam*=lamp.y/(1.+.009*d*d)*(1.-smoothstep(17.,29.,d));
    // Zero ambient light. At full darkness the beam alone reveals geometry.
    vec3 lit=surface*beam*vec3(1.11,1.025,.91);
    vec3 night=lit/(1.+.43*lit);
    night*=1.-.25*smoothstep(.50,1.6,length(xy));
    if (storm.x > 0.) {
        float visibility = 1.-smoothstep(.38*storm.x,storm.x,d);
        vec3 nearLight = surface*vec3(.17,.21,.27)*(1.-smoothstep(0.,3.4,d));
        night = (night + nearLight)*visibility;
        if (storm.y > .5) {
            // Moving sheets of powder scatter the light, with stronger
            // extinction through the outer half of the cone.
            float sheet = sin(8.*xy.x+24.*xy.y-3.*storm.z+.7*sin(19.*xy.y+storm.z));
            float gust = .7+.16*sheet+.14*sin(16.*xy.y+1.7*storm.z);
            float scatter = gust*smoothstep(.3,5.,d);
            vec3 haze = vec3(.21,.32,.43)*lamp.y*(.72*spill+.28*spot);
            night = mix(night,haze,.63*scatter) + haze*scatter*.15;
        }
    }
    finalColor=vec4(mix(surface,night,lamp.x),1);
}
