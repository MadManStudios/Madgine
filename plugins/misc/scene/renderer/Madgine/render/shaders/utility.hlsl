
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