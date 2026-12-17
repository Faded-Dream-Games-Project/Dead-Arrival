#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec2 vertexTexCoord;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
out vec3 pos;
out vec3 norm;
out vec2 uv;
out vec3 tint;
void main(){
    gl_Position=mvp*vec4(vertexPosition,1.);
    pos=(matModel*vec4(vertexPosition,1.)).xyz;
    norm=vertexNormal;
    uv=vertexTexCoord;
    tint=vertexColor.rgb;
}
