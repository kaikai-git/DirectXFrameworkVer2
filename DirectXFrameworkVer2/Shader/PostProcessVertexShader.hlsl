#include "PostProcess.hlsli"

VS_OUT main(VS_IN input)
{
	VS_OUT output;
	output.position = float4(input.position, 1.0f);
	output.uv = input.uv;
	return output;
}
