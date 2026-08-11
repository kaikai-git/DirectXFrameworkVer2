#include "CommonImage.hlsli"

float4 main(in PS_IN input) : SV_TARGET
{
    return input.col;
}
