#include "CommonUI.hlsli"

float4 main(PS_IN input) : SV_TARGET
{
    //頂点色をそのまま表示
    return input.color;
}
