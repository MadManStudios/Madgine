#include "Madgine/render/shadinglanguage/hdr.hlsl"
#include "light.hlsl"


struct LightPerFrame
{
    float3 ambient;
    
    int pointLightCount;

    DirectionalShadowLight light;

    PointShadowLight pointLights[2];
};


ConstantBuffer<LightPerFrame> frame : register(b1);

SamplerState texSampler : register(s0);
SamplerState clampSampler : register(s1);

Texture2DMS<float> shadowDepthMap : register(t0, space3);
TextureCube<float> pointShadowDepthMaps0 : register(t1, space3);
TextureCube<float> pointShadowDepthMaps1 : register(t2, space3);


export HDRShaderOutput lighting(LightingInput IN)
{
    
    HDRShaderOutput OUT;
    
    float3 specularColor = float3(1.0, 1.0, 1.0);
	

    float3 lightDiffuseIntensity = frame.ambient;
    float3 lightSpecularIntensity = float3(0.0, 0.0, 0.0);
		
    castDirectionalShadowLight(
		lightDiffuseIntensity,
		lightSpecularIntensity,
		frame.light,
		IN.viewPos,
		IN.normal,
		shadowDepthMap,
		IN.shininess
	);
    for (int i = 0; i < frame.pointLightCount; ++i)
    {
        if (i == 0)
            castPointShadowLight(
				lightDiffuseIntensity,
				lightSpecularIntensity,
				frame.pointLights[i],
				IN.viewPos.xyz / IN.viewPos.w,
				IN.normal,
				pointShadowDepthMaps0,
				texSampler,
				IN.shininess
			);
        else
            castPointShadowLight(
				lightDiffuseIntensity,
				lightSpecularIntensity,
				frame.pointLights[i],
				IN.viewPos.xyz / IN.viewPos.w,
				IN.normal,
				pointShadowDepthMaps1,
				texSampler,
				IN.shininess
			);
    }

    OUT.fragColor =
		float4(
			lightDiffuseIntensity * IN.albedo.xyz +
			lightSpecularIntensity * specularColor.xyz,
			IN.albedo.a
		);
    

    OUT.brightColor = float4(IN.emissiveColor, 1.0);
    float brightness = dot(OUT.fragColor.rgb, float3(0.2126, 0.7152, 0.0722));
    if (brightness > 1.0)
        OUT.brightColor.rgb += OUT.fragColor.rgb;

    OUT.fragColor.rgb += IN.emissiveColor;
	
    return OUT;
}
