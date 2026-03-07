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
	mTextures = AssimpPerse::GetTextures();		//テクスチャ取得

	//頂点データ作成
	for (const auto& mv : vertices)
	{
		for (auto& v : mv)
		{
			VERTEX_3D vertex{};
			vertex.position = DirectX::SimpleMath::Vector3(v.pos.x, v.pos.y, v.pos.z);
			vertex.normal = DirectX::SimpleMath::Vector3(v.normal.x, v.normal.y, v.normal.z);
			vertex.uv = DirectX::SimpleMath::Vector2(v.texcoord.x, v.texcoord.y);
			vertex.color = DirectX::SimpleMath::Color(v.color.r, v.color.g, v.color.b, v.color.a);

			mVertices.emplace_back(vertex);
		}
	}

	// インデックスデータ作成
	for (const auto& mi : indices)
	{
		for (auto& index : mi)
		{
			mIndices.emplace_back(index);
		}
	}

	// サブセットデータ作成
	for (const auto& sub : subsets)
	{
		SUBSET subset{};
		subset.vertexBase = sub.vertexBase; // 頂点の開始位置
		subset.vertexNum = sub.vertexNum; // サブセット内の頂点数
		subset.indexBasa = sub.indexBase;  // インデックスの開始位置
		subset.indexNum = sub.indexNum; // サブセット内のインデックス数
		subset.MtrlName = sub.mtrlName; // マテリアル名
		subset.materialIdx = sub.materialIndex; // マテリアル配列のインデックス
		mSubsets.emplace_back(subset);
	}

	// マテリアルデータ作成
	for (const auto& m : materials)
	{
		MATERIAL material{};
		material.ambient = DirectX::SimpleMath::Color(
			m.ambient.r, m.ambient.g, m.ambient.b, m.ambient.a);
		material.diffuse = DirectX::SimpleMath::Color(
			m.diffuse.r, m.diffuse.g, m.diffuse.b, m.diffuse.a);


		material.specular = DirectX::SimpleMath::Color(
			m.specular.r, m.specular.g, m.specular.b, m.specular.a);
		material.emission = DirectX::SimpleMath::Color(
			m.emission.r, m.emission.g, m.emission.b, m.emission.a);
		material.shiness = m.shininess;

		if (m.textureName.empty())	//テクスチャがない場合の処理
		{
			material.TextureEnable = FALSE;
			mTextureNames.emplace_back("");
		}
		else
		{
			material.TextureEnable = TRUE;
			mTextureNames.emplace_back(m.textureName);
		}

		mMaterials.emplace_back(material);
	}
}
