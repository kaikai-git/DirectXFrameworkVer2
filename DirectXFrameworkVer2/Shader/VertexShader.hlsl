#include "CommonImage.hlsli"

PSInput main(in VSInput input)
{
    PSInput output;
    
    matrix wvp;
    wvp = mul(world, view);
    wvp = mul(wvp, projection);
    output.pos = mul(input.pos, wvp);
    
    
    output.col = input.col;
    output.tex = input.tex;
    return output;
}
