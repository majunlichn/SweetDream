#version 450

layout(set = 0, binding = 0) uniform texture2D uiTexture;
layout(set = 1, binding = 0) uniform sampler uiSampler;

layout(location = 0) in struct
{
    vec4 color;
    vec2 uv;
} inVertex;
layout(location = 0) out vec4 outColor;

vec3 srgbToLinear(vec3 color)
{
    return mix(pow((color + 0.055) / 1.055, vec3(2.4)), color / 12.92,
               lessThanEqual(color, vec3(0.04045)));
}

void main()
{
    vec4 color = inVertex.color * texture(sampler2D(uiTexture, uiSampler), inVertex.uv);
    // The sRGB attachment encodes the linear RGB after blending.
    outColor = vec4(srgbToLinear(color.rgb), color.a);
}
