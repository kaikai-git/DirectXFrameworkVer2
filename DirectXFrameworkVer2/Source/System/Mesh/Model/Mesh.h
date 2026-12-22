#pragma once
#include <vector>
#include <SimpleMath.h>
#include <string>
#include "VertexTypes.h"

/**
 * @brief メッシュローカル空間の軸平行境界を保持する
 */
struct MeshBounds
{
	DirectX::SimpleMath::Vector3 min = DirectX::SimpleMath::Vector3::Zero;
	DirectX::SimpleMath::Vector3 max = DirectX::SimpleMath::Vector3::Zero;
	bool isValid = false;

	DirectX::SimpleMath::Vector3 GetCenter() const
	{
		return isValid ? (min + max) * 0.5f : DirectX::SimpleMath::Vector3::Zero;
	}

	DirectX::SimpleMath::Vector3 GetSize() const
	{
		return isValid ? max - min : DirectX::SimpleMath::Vector3::Zero;
	}

	bool IsValid() const { return isValid; }
};

//サブセット
struct Subset
{
	std::string materialName;		//マテリアル名
	unsigned int indexNum = 0;	//インデックス数
	unsigned int vertexNum = 0;	//頂点数
	unsigned int indexBase = 0;	//開始インデックス
	unsigned int vertexBase = 0;	//頂点ベース
	unsigned int materialIdx = 0;	//マテリアルの番号
};

/** @brief モデルの材質と最低照度をシェーダーの定数バッファに渡す */
struct MaterialData
{
	DirectX::SimpleMath::Color ambient;	//環境反射
	DirectX::SimpleMath::Color diffuse;	//拡散反射
	DirectX::SimpleMath::Color specular;//鏡面反射
	DirectX::SimpleMath::Color emission;//発光
	float shiness;						//光沢の滑らかさ
	BOOL textureEnable;				//テクスチャを使うか否かのフラグ
	float minimumLighting = 0.0f;	///< テクスチャの色に掛ける照明の下限
	float padding = 0.0f;
};

//3Dの形として最小情報のみ定義
class Mesh
{
protected:
	std::vector<Vertex3D>	mVertices;	//頂点座標群
	std::vector<unsigned int> mIndices;	//インデックスデータ群

public:
	//頂点データ取得 戻り値も変数も変更できない
	const std::vector<Vertex3D>& GetVertices()const
	{
		return mVertices;
	}

	//インデックスデータ取得
	const std::vector<unsigned int>& GetIndices()const
	{
		return mIndices;
	}
};
