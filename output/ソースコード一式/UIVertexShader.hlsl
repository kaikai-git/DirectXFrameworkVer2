#include "CommonUI.hlsli"

PSInput main(VSInput input)
{
    PSInput output;
    
    float2 ndcPosition;    
    
    //左上原点のピクセル座標をNDC座標へ変換する
    ndcPosition.x = (input.position.x / screenSize.x) * 2.0f - 1.0f;
    
    //ピクセル座標とNDCは上下が逆のため反転させる必要がある。
    ndcPosition.y = 1.0f - input.position.y / screenSize.y * 2.0f;

    
    output.position = float4(
        ndcPosition.x,
        ndcPosition.y,
        0.0f,
        1.0f
    );
    
    output.color = input.color;
    output.uv = input.uv;
    
    return output;
}
