// GBufferRenderPass: writes the surface attributes of every pixel (sample) into the G-buffer.
//   target 0: albedo.rgb, 1
//   target 1: view space normal (octahedral encoded, xy), shininess, 1
//   target 2: emissive.rgb, 1
// Every alpha is 1: blending stays enabled globally, so each target must replace the old value.

#include "Madgine/render/shadinglanguage/distancefield.hlsl"
#include "Madgine/render/shadinglanguage/memory.hlsl"
#include "Madgine/render/shadinglanguage/normalencoding.hlsl"
#include "light.hlsl"

struct GBufferOutput
{
    float4 albedo : SV_Target0;
    float4 normal : SV_Target1;
    float4 emissive : SV_Target2;
};

export GBufferOutput gbuffer_encode(LightingInput IN)
{
    float4 albedo = IN.albedo;
    
    // No blending in the G-buffer: (mostly) transparent surfaces are cut out
    if (albedo.a < 0.5)
        discard;

    GBufferOutput OUT;
    OUT.albedo = float4(albedo.rgb, 1.0);
    OUT.normal = float4(encodeNormal(normalize(IN.normal)), IN.shininess, 1.0);
    OUT.emissive = float4(IN.emissiveColor, 1.0);
    return OUT;
}

export LightingInput gbuffer_decode(GBufferOutput IN)
{
    LightingInput OUT;
    
    OUT.albedo = IN.albedo;
    OUT.normal = decodeNormal(IN.normal.xy);
    OUT.shininess = IN.normal.z;
    OUT.emissiveColor = IN.emissive.rgb;
    
    return OUT;
}
