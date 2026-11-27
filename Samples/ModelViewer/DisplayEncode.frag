#version 450
#extension GL_EXT_samplerless_texture_functions : require

layout(constant_id = 0) const bool encodeSrgb = false;
layout(set = 0, binding = 0) uniform texture2D sceneColor;
layout(location = 0) out vec4 outColor;

void main()
{
    vec4 linear = texelFetch(sceneColor, ivec2(gl_FragCoord.xy), 0);
    vec3 rgb = clamp(linear.rgb, 0.0, 1.0);
    if (encodeSrgb)
        rgb = mix(1.055 * pow(rgb, vec3(1.0 / 2.4)) - 0.055, 12.92 * rgb,
                  lessThanEqual(rgb, vec3(0.0031308)));
    outColor = vec4(rgb, linear.a);
}
