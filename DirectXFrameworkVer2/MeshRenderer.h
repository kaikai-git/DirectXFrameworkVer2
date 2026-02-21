#pragma once
#include "Component.h"
#include <SimpleMath.h>
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "Shader.h"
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
class MeshRenderer :
    public Component
{

private:
    //頂点データ
   std::vector<VERTEX_2D> vertices;

   std::vector<unsigned short>indices;
   IndexBuffer indexBuffer;             //インデックスバッファ
   VertexBuffer<VERTEX_2D> vertexBuffer;
   Shader shader;
   Transform* transform = nullptr;
public:
    MeshRenderer(GameObject* owner, const int& updateOrder);
    void Start()override;
    void Draw(Renderer* renderer)override;

};

