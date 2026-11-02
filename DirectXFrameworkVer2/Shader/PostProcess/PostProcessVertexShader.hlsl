#include "PostProcess.hlsli"

VSOutput main(VSInput input)
{
	VSOutput output;
	output.position = float4(input.position, 1.0f);
	output.uv = input.uv;
	return output;
}
