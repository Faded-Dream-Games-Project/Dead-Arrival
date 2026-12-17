#version 330
in vec3 vertexPosition,vertexNormal;
in vec4 vertexColor;
uniform mat4 matModel,mvp;
out vec3 localPos,worldPos,norm,paint;
void main(){
    gl_Position=mvp*vec4(vertexPosition,1.);
    worldPos=(matModel*vec4(vertexPosition,1.)).xyz;
    norm=normalize(mat3(matModel)*vertexNormal);
    localPos=vertexPosition;
    paint=vertexColor.rgb;
}
