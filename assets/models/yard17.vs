#version 330

in vec3 vertexPosition;
in vec3 vertexNormal;
in vec2 vertexTexCoord;
in vec4 vertexBoneIndices;
in vec4 vertexBoneWeights;

uniform mat4 mvp;
uniform mat4 matNormal;
uniform mat4 boneMatrices[32];

// Positive masks hide the lost groups. A negative mask renders only
// the detached piece, using exactly the same skin weights and cut.
uniform int sever;
out float removed;
float hidden(int j)
{
    int bit = j==4 ? 16 : j<5 ? 0 : (1 << ((j-5)/3));
    return (abs(sever) & bit)!=0 ? 1.0 : 0.0;
}

out vec2 uv;
out vec3 crystalPos;
out vec3 light;

void main()
{
    ivec4 joint = ivec4(vertexBoneIndices);
    removed = dot(vertexBoneWeights,vec4(hidden(joint.x),hidden(joint.y),hidden(joint.z),hidden(joint.w)));
    if (sever<0) removed=1.-removed;
    mat4 skin = boneMatrices[joint.x]*vertexBoneWeights.x
              + boneMatrices[joint.y]*vertexBoneWeights.y
              + boneMatrices[joint.z]*vertexBoneWeights.z
              + boneMatrices[joint.w]*vertexBoneWeights.w;
    vec3 n = normalize(mat3(matNormal)*mat3(skin)*vertexNormal);
    float key = max(dot(n, normalize(vec3(-0.45, 0.80, 0.48))), 0.0);
    float fill = max(dot(n, normalize(vec3(0.55, 0.3, -0.75))), 0.0);
    light = vec3(0.68, 0.69, 0.70) + key*vec3(0.63, 0.59, 0.52)
          + fill*vec3(0.26, 0.36, 0.44);
    crystalPos = vertexPosition;
    uv = vertexTexCoord;
    gl_Position = mvp*skin*vec4(vertexPosition, 1.0);
}
