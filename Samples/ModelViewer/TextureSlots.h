#pragma once

#include <SweetDream/Scene/Material.h>

#include <array>

namespace sd
{

struct TextureSlot
{
    const char* label;
    std::optional<TextureBinding> Material::* binding;
    bool srgb = false;
}; // struct TextureSlot

// Order matches the UV indices and sampler bindings (starting at 1) in PbrForward.frag.
inline constexpr std::array TextureSlots{
    TextureSlot{.label = "Base color", .binding = &Material::m_baseColorTexture, .srgb = true},
    TextureSlot{.label = "Metallic / roughness", .binding = &Material::m_metallicRoughnessTexture},
    TextureSlot{.label = "Normal", .binding = &Material::m_normalTexture},
    TextureSlot{.label = "Occlusion", .binding = &Material::m_occlusionTexture},
    TextureSlot{.label = "Emissive", .binding = &Material::m_emissiveTexture, .srgb = true},
};

} // namespace sd
