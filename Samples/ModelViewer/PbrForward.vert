#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec4 inColor;
layout(location = 3) in vec4 inUv;
layout(location = 4) in vec4 inTangent;

layout(set = 0, binding = 0, std140) uniform View
{
    mat4 viewProjection;
    vec4 eye;
    vec4 lighting;
} view;

layout(push_constant) uniform Object
{
    mat4 model;
    mat4 normal;
} object;

layout(location = 0) out vec3 position;
layout(location = 1) out vec3 normal;
layout(location = 2) out vec4 color;
layout(location = 3) out vec4 uv;
layout(location = 4) flat out float orientation;
layout(location = 5) out vec4 tangent;

void main()
{
    vec4 world = object.model * vec4(inPosition, 1.0);
    position = world.xyz;
    normal = mat3(object.normal) * inNormal;
    color = inColor;
    uv = inUv;
    orientation = object.normal[3][3];
    tangent = vec4(mat3(object.model) * inTangent.xyz, inTangent.w * orientation);
    gl_Position = view.viewProjection * world;
    gl_PointSize = 1.0;
}
