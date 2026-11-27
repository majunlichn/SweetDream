#version 450

layout(constant_id = 0) const bool surface = true;

layout(set = 0, binding = 0, std140) uniform View
{
    mat4 viewProjection;
    vec4 eye; // World-space camera position (w = 1) or direction to the camera (w = 0).
    vec4 lighting; // Exposure multiplier, key light, ambient light.
} view;

layout(set = 1, binding = 0, std140) uniform Material
{
    vec4 baseColor;
    vec4 emissiveCutoff;
    vec4 factors;  // metallic, roughness, normal scale, occlusion strength
    ivec4 modes;   // alpha mode, double sided, unused, unused
    ivec4 uvSets;  // base color, metallic-roughness, normal, occlusion (-1 if absent)
    ivec4 extraUv; // emissive
} material;
layout(set = 1, binding = 1) uniform sampler2D baseColorMap;
layout(set = 1, binding = 2) uniform sampler2D metallicRoughnessMap;
layout(set = 1, binding = 3) uniform sampler2D normalMap;
layout(set = 1, binding = 4) uniform sampler2D occlusionMap;
layout(set = 1, binding = 5) uniform sampler2D emissiveMap;

layout(location = 0) in vec3 position;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec4 color;
layout(location = 3) in vec4 uv;
layout(location = 4) flat in float orientation;
layout(location = 5) in vec4 tangent;
layout(location = 0) out vec4 outColor;

vec2 texCoord(int setIndex)
{
    return setIndex == 0 ? uv.xy : uv.zw;
}

vec3 unitOr(vec3 v, vec3 fallback)
{
    float magnitude = length(v);
    return magnitude > 0.0 ? v / magnitude : fallback;
}

vec3 shadingNormal(vec3 v, bool front)
{
    vec3 dx = dFdx(position);
    vec3 dy = dFdy(position);
    vec3 face = unitOr(cross(dx, dy), v);
    face *= dot(face, v) < 0.0 ? -1.0 : 1.0;
    vec3 n = unitOr(normal, front ? face : -face);
    if (material.uvSets.z >= 0)
    {
        vec2 coord = texCoord(material.uvSets.z);
        vec3 sampleNormal = texture(normalMap, coord).xyz * 2.0 - 1.0;
        sampleNormal.xy *= material.factors.z;
        vec2 ux = dFdx(coord);
        vec2 uy = dFdy(coord);
        vec3 t = tangent.xyz - n * dot(n, tangent.xyz);
        float handedness = sign(tangent.w);
        if (handedness == 0.0 || dot(t, t) == 0.0)
        {
            // Without a usable authored tangent, derive a basis from the normal map's UV set.
            float det = ux.x * uy.y - ux.y * uy.x;
            t = (dx * uy.y - dy * ux.y) * sign(det);
            t -= n * dot(n, t);
            vec3 b = (dy * ux.x - dx * uy.x) * sign(det);
            handedness = dot(cross(n, t), b) < 0.0 ? -1.0 : 1.0;
        }
        if (dot(t, t) > 0.0)
        {
            t = normalize(t);
            vec3 b = cross(n, t) * handedness;
            n = unitOr(mat3(t, b, n) * sampleNormal, n);
        }
    }
    return front ? n : -n;
}

void main()
{
    bool front = gl_FrontFacing == (orientation >= 0.0);
    vec4 base = material.baseColor * color;
    if (material.uvSets.x >= 0)
        base *= texture(baseColorMap, texCoord(material.uvSets.x));
    vec3 emissive = material.emissiveCutoff.rgb;
    if (material.extraUv.x >= 0)
        emissive *= texture(emissiveMap, texCoord(material.extraUv.x)).rgb;

    vec3 shaded = base.rgb;
    if (surface)
    {
        vec3 v = unitOr(view.eye.xyz - position * view.eye.w, vec3(0.0, 0.0, 1.0));
        vec3 n = shadingNormal(v, front);
        vec2 mr = material.factors.xy;
        if (material.uvSets.y >= 0)
            mr *= texture(metallicRoughnessMap, texCoord(material.uvSets.y)).bg;
        float metallic = clamp(mr.x, 0.0, 1.0);
        float roughness = clamp(mr.y, 0.045, 1.0);
        float ao = 1.0;
        if (material.uvSets.w >= 0)
            ao = mix(1.0, texture(occlusionMap, texCoord(material.uvSets.w)).r, material.factors.w);

        // Fixed studio key light with GGX specular and a small ambient term.
        const vec3 l = normalize(vec3(0.45, 0.8, 0.6));
        vec3 h = unitOr(v + l, n);
        float nv = max(dot(n, v), 0.0);
        float nl = max(dot(n, l), 0.0);
        float nh = max(dot(n, h), 0.0);
        float vh = max(dot(v, h), 0.0);
        float a2 = pow(roughness, 4.0);
        float d = nh * nh * (a2 - 1.0) + 1.0;
        float distribution = a2 / max(3.14159265 * d * d, 1e-8);
        float visibility = 0.5 / max(nl * sqrt(nv * nv * (1.0 - a2) + a2) +
                                     nv * sqrt(nl * nl * (1.0 - a2) + a2), 1e-5);
        vec3 f0 = mix(vec3(0.04), base.rgb, metallic);
        vec3 fresnel = f0 + (1.0 - f0) * pow(1.0 - vh, 5.0);
        vec3 diffuse = base.rgb * (1.0 - metallic) * (1.0 - fresnel) / 3.14159265;
        shaded = (diffuse + distribution * visibility * fresnel) * (2.5 * nl * view.lighting.y) +
                 (base.rgb * (1.0 - metallic) * 0.22 + f0 * 0.12) * (ao * view.lighting.z);
    }
    if ((surface && !front && material.modes.y == 0) ||
        (material.modes.x == 1 && base.a < material.emissiveCutoff.a))
        discard;

    // Keep highlights for compositing, but avoid infinities in the FP16 attachment.
    vec3 rgb = clamp((shaded + emissive) * view.lighting.x, -65504.0, 65504.0);
    outColor = vec4(rgb, material.modes.x == 2 ? base.a : 1.0);
}
