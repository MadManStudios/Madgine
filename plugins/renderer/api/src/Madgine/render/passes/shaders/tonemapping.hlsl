
float3 Uncharted2Tonemap(float3 x)
{
    float A = 0.15;
    float B = 0.50;
    float C = 0.10;
    float D = 0.20;
    float E = 0.02;
    float F = 0.30;

    return ((x * (A * x + C * B) + D * E) / (x * (A * x + B) + D * F)) - E / F;
}


export float4 tonemapping(float4 hdrColor) : SV_TARGET
{
    float W = 11.2;
    
    float ExposureBias = 2.0;
    float3 curr = Uncharted2Tonemap(ExposureBias * hdrColor.xyz);

    float3 whiteScale = 1.0 / Uncharted2Tonemap(W);
    float3 color = curr * whiteScale;
      

    return float4(color, 1.0);
}