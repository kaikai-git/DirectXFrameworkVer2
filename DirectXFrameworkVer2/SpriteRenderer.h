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
    std::vector<VERTEX_2D> vertices;

    std::vector<unsigned short>indices;    //4頂点あればいいのでshortがたで最適化
    IndexBuffer indexBuffer;             //インデックスバッファ
    VertexBuffer<VERTEX_2D> vertexBuffer;
    Shader shader;

    ComPtr<ID3D11ShaderResourceView>srv{};	//シェーダーリソースビュー
    std::shared_ptr<Texture> texture;

    Transform* transform = nullptr;
public:
    SpriteRenderer(GameObject* owner, const int& updateOrder = 100, const std::string filePath = "");
    ~SpriteRenderer();
    void Start()override;
    void Draw(Renderer* renderer)override;

};

