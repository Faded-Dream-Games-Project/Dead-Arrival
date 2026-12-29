#version 330
in vec3 vertexPosition,vertexNormal;
in vec4 vertexColor;
in vec2 vertexTexCoord;
out vec2 surface;
uniform mat4 matModel,mvp;
uniform vec4 sleeve;
out vec3 localPos,worldPos,norm,paint;
void main(){
    vec3 pos=vertexPosition,normal=vertexNormal;
    // Keep the glove rigid. Blend along the cloth from wrist to elbow.
    if(sleeve.w!=0.){
        bool left=sleeve.w<0.;
        vec3 wrist=left ? vec3(-.108,-.092,.029) : vec3(.038,-.135,.091);
        vec3 elbow=left ? vec3(-.418,-.287,.429) : vec3(.228,-.314,.348);
        vec3 axis=elbow-wrist;
        float along=dot(pos-wrist,axis)/dot(axis,axis);
        float t=clamp((along-.12)/.88,0.,1.);
        // Turn each cross section towards the tangent of the bend, so
        // the coat keeps its thickness as the arm swings sideways.
        vec3 a=normalize(axis),b=normalize(axis+sleeve.xyz*(6.*t*(1.-t)/.88));
        vec3 v=cross(a,b),radial=pos-wrist-axis*along;
        float scale=1./max(.01,1.+dot(a,b));
        pos+=sleeve.xyz*t*t*(3.-2.*t)+cross(v,radial)+cross(v,cross(v,radial))*scale;
        normal+=cross(v,normal)+cross(v,cross(v,normal))*scale;
    }
    gl_Position=mvp*vec4(pos,1.);
    worldPos=(matModel*vec4(pos,1.)).xyz;
    norm=normalize(mat3(matModel)*normal);
    localPos=vertexPosition;
    paint=vertexColor.rgb;
    surface=abs(vertexColor.a*255.-254.)<.1 ? vertexTexCoord : vec2(0.);
}
