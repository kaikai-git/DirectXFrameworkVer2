#include "StaticMesh.h"
#include "AssimpPerse.h"

void StaticMesh::Load(std::string fileName, std::string textureDirectory)
{
	std::vector<AssimpPerse::SUBSET> subsets{};					//サブセット情報
	std::vector<std::vector<AssimpPerse::VERTEX>>vertices{};	//頂点データ（メッシュ単位）
	std::vector<std::vector<unsigned int>> indices{};			//インデックスデータ メッシュ単位
	std::vector<AssimpPerse::MATERIAL>materials{};				//マテリアル
	std::vector<std::unique_ptr<Texture>>embededTextures{};		//内蔵テクスチャ群

	//assimpを使用してモデルデータを取得
	AssimpPerse::GetModelData(fileName, textureDirectory);

	subsets = AssimpPerse::GetSubsets();	//サブセット情報取得
	vertices = AssimpPerse::GetVertices();	//頂点データ(メッシュ単位）
	indices = AssimpPerse::GetIndices();		//インデックスデータ(メッシュ単位）
	materials = AssimpPerse::GetMaterials();	//マテリアル取得
	textures = AssimpPerse::GetTextures();		//テクスチャ取得

	//頂点データ作成
	for (const auto& mv : vertices)
	{
		for (auto& v : mv)
		{
			VERTEX_3D vertex{};
			vertex.position = DirectX::SimpleMath::Vector3(v.pos.x, v.pos.y, v.pos.z);
		}
	}
}
