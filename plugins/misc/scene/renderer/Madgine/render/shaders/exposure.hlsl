#include "Madgine/render/shadinglanguage/hdr.hlsl"

struct ExposureData
{    
    float exposure;
};
ConstantBuffer<ExposureData> exposureData : register(b2);

export HDRShaderOutput exposure(HDRShaderOutput hdrColor)
{
    hdrColor.fragColor.xyz *= exposureData.exposure;
    hdrColor.brightColor.xyz *= exposureData.exposure;
    return hdrColor;    
}