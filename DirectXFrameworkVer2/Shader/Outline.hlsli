// C++ 側の OutlineConstants と一致する 32 バイトのレイアウトを維持する。
cbuffer OutlineBuffer : register(b5)
{
    float4 outlineColor;
    float outlineWidth;
    float3 outlinePadding;
};
