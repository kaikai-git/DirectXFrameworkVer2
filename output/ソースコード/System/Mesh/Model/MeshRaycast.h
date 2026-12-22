#pragma once
#include <SimpleMath.h>
#include <string>
#include <vector>
#include "Mesh.h"
#include "Physics/Physics.h"

/**
 * @brief 描画に使う頂点・インデックスとワールド空間のレイの交差を、画面に見えている面だけで判定する処理をまとめる
 */
namespace MeshRaycast
{
	/**
	 * @brief レイとの交差判定に使う、描画中のメッシュの頂点・インデックスと配置をまとめる
	 */
	struct MeshRaycastInput
	{
		const std::vector<Vertex3D>* vertices = nullptr;		//描画に使う頂点。スキニング済みの頂点も渡せる
		const std::vector<unsigned int>* indices = nullptr;	//三角形リストのインデックス
		const std::vector<Subset>* subsets = nullptr;			//サブセット。nullptrか空ならインデックス全体を1つの三角形リストとして扱う
		const MeshBounds* localBounds = nullptr;				//三角形を調べる前に交差しないメッシュを除くための範囲。頂点を変形している場合はnullptr
		std::string skippedMaterialName;						//描画しないサブセットのマテリアル名。空なら全サブセットを判定する
		DirectX::SimpleMath::Matrix world = DirectX::SimpleMath::Matrix::Identity;	//メッシュのローカル空間からワールド空間への行列
	};

	/**
	 * @brief レイが最初に当たる、カメラ側を向いた三角形までの距離を求める
	 *
	 * 描画は裏面カリングするため、レイから見て裏を向いた三角形には当たらないものとして扱う。
	 * @param ray 判定するワールド空間のレイ
	 * @param input 判定するメッシュ
	 * @param outDistance レイの始点から最初に当たった三角形までのワールド空間の距離
	 * @return レイの長さの範囲内で三角形に当たった場合はtrue
	 */
	bool Raycast(const Physics::Ray& ray, const MeshRaycastInput& input, float& outDistance);
}
