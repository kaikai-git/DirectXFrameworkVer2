#pragma once
#include "Component.h"
#include <SimpleMath.h>
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "Shader.h"
#include <memory>

#include "Texture.h"

using namespace DirectX::SimpleMath;


//2D頂点データ
struct VERTEX_2D
{
    DirectX::SimpleMath::Vector3 position;
    // DirectX::SimpleMath::Vector3 normal;
    DirectX::SimpleMath::Color color;
    DirectX::SimpleMath::Vector2 uv;
};

class Transform;
class SpriteRenderer :
    public Component
{

private:
    //頂点データ
    std::vector<VERTEX_2D> mVertices;

    std::vector<unsigned short>mIndices;    //4頂点あればいいのでshortがたで最適化
    IndexBuffer mIndexBuffer;             //インデックスバッファ
    VertexBuffer<VERTEX_2D> mVertexBuffer;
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

