#include "CommonImage.hlsli"

float4 main(in PSInput input) : SV_TARGET
{
    return input.col;
}
