#pragma once
#include "Component.h"
#include <SimpleMath.h>
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "Shader.h"
#include "VertexTypes.h"
#include <memory>

#include "Texture.h"

using namespace DirectX::SimpleMath;


class Transform;
class SpriteRenderer : public Component
{
	DECLARE_COMPONENT(SpriteRenderer)


private:
    //頂点データ
    std::vector<Vertex2D> mVertices;

    std::vector<unsigned short>mIndices;    //4頂点あればいいのでshortがたで最適化
    IndexBuffer mIndexBuffer;             //インデックスバッファ
    VertexBuffer<Vertex2D> mVertexBuffer;
    Shader mShader;

    ComPtr<ID3D11ShaderResourceView>mSrv{};	//シェーダーリソースビュー
    std::shared_ptr<Texture> mTexture;

    Transform* transform = nullptr;

    std::string currentSpriteKey;
public:
    SpriteRenderer(GameObject* owner, const int& updateOrder = 100, const std::string assetKey = "Default");
    ~SpriteRenderer();
    void Start()override;
    void Draw(Renderer* renderer)override;
    void SetSprite();
    void SetSprite(const std::string& filepath);

    void LoadComponent(const nlohmann::json& compJson)override;       //コンポーネント情報の読み込み
    nlohmann::json SaveComponent()override;                    //コンポーネント情報の保存
    void DebugComponent()override;
};

