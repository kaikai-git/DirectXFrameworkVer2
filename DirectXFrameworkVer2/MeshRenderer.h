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
   
   IndexBuffer             indexBuffer;     //インデックスバッファ
   VertexBuffer<VERTEX_3D> vertexBuffer;
   int                     indexNum = 0;    //インデックス数
   //Shader shader;

   //ComPtr<ID3D11ShaderResourceView>srv{};	//シェーダーリソースビュー
   //std::shared_ptr<Texture> texture;

   //Transform* transform = nullptr;
public:
    MeshRenderer(GameObject* owner, const int& updateOrder, std::u8string modelFile, std::string texDirectory);
    ~MeshRenderer();
    void Start()override;
    void Draw(Renderer* renderer)override;

};

