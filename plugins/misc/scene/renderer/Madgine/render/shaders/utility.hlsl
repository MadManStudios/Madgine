
#include "scene.hlsl"


export LightingInput normals(FragmentData IN)
{
    LightingInput OUT;
    
    OUT.albedo = float4(normalize(IN.normal), 1.0f);
    OUT.emissiveColor = float3(0.0f, 0.0f, 0.0f);
    OUT.normal = IN.normal;
    OUT.shininess = 0.0f;
    OUT.viewPos = IN.viewPos;
    
    return OUT;
    
}

export LightingInput userData(FragmentData IN)
{
    LightingInput OUT;
    
    float3 colors[8] =
    {
        float3(0, 0, 0),
        float3(1, 0, 0),
        float3(0, 1, 0),
        float3(1, 1, 0),
        float3(0, 0, 1),
        float3(1, 0, 1),
        float3(0, 1, 1),
        float3(1, 1, 1)
    };
    
    OUT.albedo = float4(colors[IN.userData.x], 1.0f);
    OUT.emissiveColor = float3(0.0f, 0.0f, 0.0f);
    OUT.normal = IN.normal;
    OUT.shininess = 0.0f;
    OUT.viewPos = IN.viewPos;
    
    return OUT;
}