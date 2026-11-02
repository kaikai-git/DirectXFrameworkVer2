#pragma once
#include "Component.h"
#include <SimpleMath.h>
#include <memory>

#include "Texture.h"

using namespace DirectX::SimpleMath;


class Transform;
class SpriteRenderer : public Component
{
	DECLARE_COMPONENT(SpriteRenderer)


private:
    // 四角形の頂点・インデックスとShaderは、全インスタンスでSpriteQuadRendererのものを共有する

    ComPtr<ID3D11ShaderResourceView>mSrv{};	//シェーダーリソースビュー
    std::shared_ptr<Texture> mTexture;


    std::string mCurrentSpriteKey;
public:
    SpriteRenderer(GameObject* owner, const int& updateOrder = 100, const std::string assetKey = "Default");
    ~SpriteRenderer();
    void StartRuntime()override;
    void Draw(Renderer* renderer)override;
    void SetSprite();
    void SetSprite(const std::string& filepath);

    void LoadComponent(const nlohmann::json& compJson)override;       //コンポーネント情報の読み込み
    nlohmann::json SaveComponent()override;                    //コンポーネント情報の保存
    void DebugComponent()override;
};

