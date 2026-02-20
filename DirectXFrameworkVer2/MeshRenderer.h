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
    Vector3 position;
    Color   color;
    Vector2 uv;
};

class MeshRenderer :
    public Component
{

private:
    //頂点データ
   std::vector<VERTEX_2D> vertices;

   std::vector<unsigned int>indices;
   IndexBuffer indexBuffer;             //インデックスバッファ
   VertexBuffer<VERTEX_2D> vertexBuffer;
   Shader shader;

public:
    MeshRenderer(GameObject* owner, const int& updateOrder);
    void Draw(Renderer* renderer)override;

};

