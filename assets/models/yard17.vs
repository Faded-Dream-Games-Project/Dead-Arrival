#version 330

in vec3 vertexPosition;
in vec3 vertexNormal;
in vec2 vertexTexCoord;
in vec4 vertexBoneIndices;
in vec4 vertexBoneWeights;

uniform mat4 mvp;
uniform mat4 matNormal;
uniform mat4 boneMatrices[32];

out vec2 uv;
out vec3 crystalPos;
out vec3 light;

void main()
{
    ivec4 joint = ivec4(vertexBoneIndices);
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
