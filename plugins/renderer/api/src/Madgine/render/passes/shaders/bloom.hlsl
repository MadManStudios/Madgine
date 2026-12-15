
struct BloomData
{
    float4x4 clipSpace;
    float bloomIntensity;
};
ConstantBuffer<BloomData> data : register(b0);

Texture2D input : register(t0, space2);
Texture2D blurred : register(t0, space3);

SamplerState texSampler : register(s0);


struct AppData
{
    float3 aPos : POSITION0;
};


struct FragmentData
{
    float4 position : SV_Position;
    float2 texCoord : TEXCOORD0;
};


export FragmentData bloom_VS(AppData IN)
{
    FragmentData OUT;

    OUT.texCoord = (IN.aPos.xy * float2(1.0, -1.0) + float2(1.0, 1.0)) * 0.5;
    // Same orientation as the input on every backend
    OUT.position = mul(data.clipSpace, float4(IN.aPos, 1.0));

    return OUT;
}



export float4 bloom_PS(FragmentData IN) : SV_TARGET
{   
    float3 hdrColor = input.Sample(texSampler, IN.texCoord).rgb;
    float3 bloomColor = blurred.Sample(texSampler, IN.texCoord).rgb;
    hdrColor += bloomColor * data.bloomIntensity; // additive blending
    // tone mapping
    
    return float4(hdrColor, 1.0);

}
