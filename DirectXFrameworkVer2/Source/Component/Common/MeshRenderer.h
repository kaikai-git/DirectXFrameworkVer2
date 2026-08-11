#pragma once
#include "Component.h"
#include <SimpleMath.h>
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "Shader.h"
#include <memory>
#include "Material.h"

#include "Texture.h"

using namespace DirectX::SimpleMath;


class StaticMesh;
class Transform;
class MeshRenderer :
    public Component
{

private:
   
   //描画の貯めの情報（メッシュに関わる情報）
   IndexBuffer             mIndexBuffer;     //インデックスバッファ
   VertexBuffer<VERTEX_3D> mVertexBuffer;
   int                     mIndexNum = 0;    //インデックス数

   //描画の貯めの情報（見た目に関わる部分）
   std::vector<std::unique_ptr<Material>>mMaterials;
   std::vector<SUBSET>mSubsets;
   Shader mShader;
   std::vector<std::shared_ptr<Texture::TextureType>>mTextures;  //テクスチャ


   std::string currentModelKey = "Default";
   std::string currentTexKey = "Default";
   bool mDrawMesh = true;
   std::shared_ptr<StaticMesh>mStaticMesh;

   //ComPtr<ID3D11ShaderResourceView>srv{};	//シェーダーリソースビュー
   //std::shared_ptr<Texture> texture;

   //Transform* transform = nullptr;

public:
    MeshRenderer(GameObject* owner, const int& updateOrder = 0, std::string modelFile = "Default", std::string texDirectory = "Default");
    ~MeshRenderer();
    void Start()override;
    void Draw(Renderer* renderer)override;
    void SetModel(std::string modelFile, std::string texDirectory);
    void LoadComponent(const nlohmann::json& compJson)override;       //コンポーネント情報の読み込み
    std::shared_ptr<StaticMesh> GetStaticMesh() { return mStaticMesh; }
    nlohmann::json SaveComponent()override;                    //コンポーネント情報の保存
    void DebugComponent()override;
};

