
//一般的なモデルに使用するピクセルシェーダー
#include "CommonModel.hlsli"

Texture2D g_texture : register(t0);
SamplerState g_SamplerState : register(s0);


float4 main(in PS_IN input) : SV_TARGET
{
    float4 color;
	
    // Sample関数→テクスチャから該当のUV位置のピクセル色を取って来る
    color = g_texture.Sample(g_SamplerState, input.tex);
    color *= input.col;
    
    // //ライティング
    float3 light = 0.0f;
    
     //アンビエントライト処理
    float3 ambientLig = 0.0f;
    ambientLig = ambientColor;
    
     //アンビエントライト反映
    light.xyz += ambientLig.xyz;
    
     //ポイントライト処理
    float3 pointLight = 0.0f;
    
    for (int i = 0; i < MAX_RENDER_LIGHTS; i++)
    {
        //ポイントライトの回数だけ回す
        if (i >= lightCount)
            break;
        
        //魔導書準拠ポイントライト
        LightData light = lights[i];
        
        //サーフェイスに入射するポイントライトの光の向きを計算
        float3 ligDir = input.worldPos - light.position;
    
         //正規化して大きさ1のベクトルにする
        ligDir = normalize(ligDir);
    
         //減衰なしのLambert拡散反射光を計算する
        float3 diffPoint = CalcLambertDiffuse(ligDir, light.color, input.nrm);
    
         //減衰なしのPhong鏡面反射光を計算する
        float3 specPoint = CalcPhongSpecular(ligDir, light.color, input.worldPos, input.nrm);
    
          //距離による影響率を計算する
         //ポイントライトとの距離を計算する
        
        
        float distance = length(input.worldPos - light.position);
    
         //影響率は距離に比例して小さくなる
        float affect = 1.0f - 1.0f / light.range * distance;
    
            //影響率がマイナスにならないように補正をかける
        if (affect < 0.0f)
        {
            affect = 0.0f;
        }
    
            //影響を指数関数的にする
        affect = pow(affect, 3.0f);
    
            //拡散反射光と鏡面反射光に減衰率を乗算して影響をよわめる
        diffPoint *= affect;
        specPoint *= affect;
        
          //光の強さを反映
        diffPoint *= light.intensity;
        specPoint *= light.intensity;
    
         //二つの反射光を合算して最終的な反射光を求める
        pointLight += diffPoint;
        pointLight += specPoint;
    }
    light.xyz += pointLight;
    
      //テクスチャカラーに乗算して出力を求める
    finalColor.xyz *= lig;

    return finalColor;
    
    return color;

}
