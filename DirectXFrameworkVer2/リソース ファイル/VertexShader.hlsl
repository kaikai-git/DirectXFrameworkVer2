#include "../CommonImage.hlsl"


PS_IN main(in VS_IN input)
{
    PS_IN output;
    
    matrix wvp;
    wvp = mul(world, view);
    wvp = mul(wvp, projection);
    output.pos = mul(input.pos, wvp);
    
    
    output.col = input.col;
    output.tex = input.tex;
    return output;
}