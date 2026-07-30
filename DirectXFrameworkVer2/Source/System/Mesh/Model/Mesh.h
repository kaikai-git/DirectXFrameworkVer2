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
	std::string MtrlName;		//マテリアル名
	unsigned int indexNum = 0;	//インデックス数
	unsigned int vertexNum = 0;	//頂点数
	unsigned int indexBase = 0;	//開始インデックス
	unsigned int vertexBase = 0;	//頂点ベース
	unsigned int materialIdx = 0;	//マテリアルの番号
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
	std::vector<VERTEX_3D>	mVertices;	//頂点座標群
	std::vector<unsigned int> mIndices;	//インデックスデータ群

public:
	//頂点データ取得 戻り値も変数も変更できない
	const std::vector<VERTEX_3D>& GetVertices()const
	{
		return mVertices;
	}

	//インデックスデータ取得
	const std::vector<unsigned int>& GetIndices()const
	{
		return mIndices;
	}
};
