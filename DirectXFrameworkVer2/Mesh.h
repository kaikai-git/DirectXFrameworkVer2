#pragma once
#include <vector>
#include <SimpleMath.h>
#include <string>
//3Dの頂点データ
struct VERTEX_3D
{
	DirectX::SimpleMath::Vector3 position;
	DirectX::SimpleMath::Vector3 normal;
	DirectX::SimpleMath::Color color;
	DirectX::SimpleMath::Vector2 uv;
};

//サブセット
struct SUBSET
{
	std::string MtrlName;
	unsigned int indexNum = 0;	//インデックス数


};

//マテリアル
struct MATERIAL
{
	DirectX::SimpleMath::Color ambient;	//環境反射
	DirectX::SimpleMath::Color diffuse;	//拡散反射
	DirectX::SimpleMath::Color specular;//鏡面反射
	DirectX::SimpleMath::Color emission;//発光
	float shiness;						//光沢の滑らかさ
	BOOL TextureEnable;				//テクスチャを使うか否かのフラグ
	BOOL Dummy[2];
};

//3Dの形として最小情報のみ定義
class Mesh
{
protected:
	std::vector<VERTEX_3D>	vertices;	//頂点座標群
	std::vector<unsigned int> indices;	//インデックスデータ群

public:
	//頂点データ取得
	const std::vector<VERTEX_3D>& GetVertices()
	{
		return vertices;
	}

	//インデックスデータ取得
	const std::vector<unsigned int>& GetIndices()
	{
		return indices;
	}
};