#include "StaticMesh.h"
#include "AssimpParse.h"
#include "OutlineGeometry.h"
#include "Physics/MathUtility.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <mutex>

/** @brief 複数スレッドからのモデル解析を直列化するための同期手段を保持する */
namespace
{
	// AssimpParseは解析結果をstatic変数に置き、getterで取り出す作りになっている。
	// ロード画面の裏のワーカーとメインスレッドが同時に解析すると、互いの結果を上書きしてしまうため、
	// 解析から取り出しまでを1人ずつ行わせる。
	std::mutex assimpParseMutex;
}

/**
 * @brief モデルを読み込み、Colliderや回転中心が共有できるローカルBoundsを確定する
 * @param fileName 読み込むモデルファイル
 * @param textureDirectory テクスチャを探すディレクトリ
 */
void StaticMesh::Load(std::string fileName, std::string textureDirectory)
{
	// 同じStaticMeshを再ロードしても、以前の頂点やBoundsが新しいモデルへ混ざらないようにする。
	mVertices.clear();
	mIndices.clear();
	mSubsets.clear();
	mMaterials.clear();
	mTextureNames.clear();
	mTextures.clear();
	mBounds = MeshBounds{};
	mOutlineVertices.clear();

	std::vector<AssimpParse::Subset> subsets{};					//サブセット情報
	std::vector<std::vector<AssimpParse::Vertex>>vertices{};	//頂点データ（メッシュ単位）
	std::vector<std::vector<unsigned int>> indices{};			//インデックスデータ メッシュ単位
	std::vector<AssimpParse::MaterialData>materials{};				//マテリアル
	std::vector<std::unique_ptr<Texture>>embededTextures{};		//内蔵テクスチャ群

	{
		std::lock_guard<std::mutex> lock(assimpParseMutex);

		//assimpを使用してモデルデータを取得
		AssimpParse::GetModelData(fileName, textureDirectory);

		subsets = AssimpParse::GetSubsets();	//サブセット情報取得
		vertices = AssimpParse::GetVertices();	//頂点データ(メッシュ単位）
		indices = AssimpParse::GetIndices();		//インデックスデータ(メッシュ単位）
		materials = AssimpParse::GetMaterials();	//マテリアル取得
		mTextures = AssimpParse::GetTextures();		//テクスチャ取得
	}

	//頂点データ作成
	for (const std::vector<AssimpParse::Vertex>& mv : vertices)
	{
		for (const AssimpParse::Vertex& v : mv)
		{
			Vertex3D vertex{};
			vertex.position = DirectX::SimpleMath::Vector3(v.pos.x, v.pos.y, v.pos.z);
			vertex.normal = DirectX::SimpleMath::Vector3(v.normal.x, v.normal.y, v.normal.z);
			vertex.uv = DirectX::SimpleMath::Vector2(v.texcoord.x, v.texcoord.y);
			vertex.color = DirectX::SimpleMath::Color(v.color.r, v.color.g, v.color.b, v.color.a);

			mVertices.emplace_back(vertex);
		}
	}

	// Boundsを利用する複数の機能で頂点走査を重複させないよう、読み込み時に一度だけ計算する。
	if (!mVertices.empty())
	{
		mBounds.min = DirectX::SimpleMath::Vector3(
			(std::numeric_limits<float>::max)(),
			(std::numeric_limits<float>::max)(),
			(std::numeric_limits<float>::max)());
		mBounds.max = DirectX::SimpleMath::Vector3(
			(std::numeric_limits<float>::lowest)(),
			(std::numeric_limits<float>::lowest)(),
			(std::numeric_limits<float>::lowest)());

		for (const Vertex3D& vertex : mVertices)
		{
			const DirectX::SimpleMath::Vector3& position = vertex.position;
			// 不正な頂点値は境界全体をNaNにし得るため除外し、有効な頂点だけでBoundsを作る。
			if (!MathUtility::IsFinite(position))
			{
				continue;
			}

			mBounds.min.x = (std::min)(mBounds.min.x, position.x);
			mBounds.min.y = (std::min)(mBounds.min.y, position.y);
			mBounds.min.z = (std::min)(mBounds.min.z, position.z);
			mBounds.max.x = (std::max)(mBounds.max.x, position.x);
			mBounds.max.y = (std::max)(mBounds.max.y, position.y);
			mBounds.max.z = (std::max)(mBounds.max.z, position.z);
			mBounds.isValid = true;
		}

		// 有効な頂点がなければ未初期化の極値を残さず、原点中心の無効Boundsに戻す。
		if (!mBounds.isValid)
		{
			mBounds = MeshBounds{};
		}
	}

	// 頂点数が多いモデルでは時間がかかるため、MeshRendererの個体ごとではなく読み込み時に一度だけ求める。
	// こうするとロード用ワーカーの中で計算を済ませられ、シーン生成の時間も短くなる。
	mOutlineVertices = OutlineGeometry::BuildVertices(mVertices);

	// インデックスデータ作成
	for (const std::vector<unsigned int>& mi : indices)
	{
		for (const unsigned int& index : mi)
		{
			mIndices.emplace_back(index);
		}
	}

	// サブセットデータ作成
	for (const AssimpParse::Subset& sub : subsets)
	{
		Subset subset{};
		subset.vertexBase = sub.vertexBase; // 頂点の開始位置
		subset.vertexNum = sub.vertexNum; // サブセット内の頂点数
		subset.indexBase = sub.indexBase;  // インデックスの開始位置
		subset.indexNum = sub.indexNum; // サブセット内のインデックス数
		subset.materialName = sub.mtrlName; // マテリアル名
		subset.materialIdx = sub.materialIndex; // マテリアル配列のインデックス
		mSubsets.emplace_back(subset);
	}

	// マテリアルデータ作成
	for (const AssimpParse::MaterialData& m : materials)
	{
		MaterialData material{};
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
			material.textureEnable = FALSE;
			mTextureNames.emplace_back("");
		}
		else
		{
			material.textureEnable = TRUE;
			mTextureNames.emplace_back(m.textureName);
		}

		mMaterials.emplace_back(material);
	}
}
