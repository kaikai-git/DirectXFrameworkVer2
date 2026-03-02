#pragma once
#include "Component.h"
#include <SimpleMath.h>
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "Shader.h"
#include <memory>

#include "Texture.h"

using namespace DirectX::SimpleMath;




class Transform;
class MeshRenderer :
    public Component
{

private:
   // //頂点データ
   //std::vector<VERTEX_2D> vertices;

   //std::vector<unsigned short>indices;
   //IndexBuffer indexBuffer;             //インデックスバッファ
   //VertexBuffer<VERTEX_2D> vertexBuffer;
   //Shader shader;

   //ComPtr<ID3D11ShaderResourceView>srv{};	//シェーダーリソースビュー
   //std::shared_ptr<Texture> texture;

   //Transform* transform = nullptr;
public:
  /*  MeshRenderer(GameObject* owner, const int& updateOrder = 100, const std::string filePath = "");
    ~MeshRenderer();
    void Start()override;
    void Draw(Renderer* renderer)override;*/

};

