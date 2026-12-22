#pragma once
#include <SimpleMath.h>
#include <optional>
#include <vector>
#include "Physics/Physics.h"

class GameObject;

/**
 * @brief エディタで画面をクリックしてオブジェクトを選ぶために、クリック位置からのレイの作成と、レイが当たる描画中のメッシュの検索をまとめる
 */
namespace EditorPicking
{
	/**
	 * @brief 画面上の位置を通り、カメラのニアクリップ面からファークリップ面まで伸びるワールド空間のレイを作る
	 * @param view 画面を映しているカメラのビュー行列
	 * @param projection 画面を映しているカメラの射影行列
	 * @param screenPosition 画面の左上を原点としたピクセル座標
	 * @param screenSize 画面の幅と高さ（ピクセル）
	 * @return 作ったレイ。画面の大きさが0か、行列から視線を逆算できない場合はstd::nullopt
	 */
	std::optional<Physics::Ray> MakeRayFromScreen(
		const DirectX::SimpleMath::Matrix& view,
		const DirectX::SimpleMath::Matrix& projection,
		const DirectX::SimpleMath::Vector2& screenPosition,
		const DirectX::SimpleMath::Vector2& screenSize);

	/**
	 * @brief レイが最初に当たる、描画中のメッシュ（MeshRenderer・SkeletalMeshRenderer）を持つGameObjectを探す
	 * @param objects 判定するGameObjectの一覧。子も親と同じく一覧に含める
	 * @param ray 判定するワールド空間のレイ
	 * @return 最も手前で当たったメッシュを持つGameObject。どれにも当たらなければnullptr
	 */
	GameObject* PickObject(const std::vector<GameObject*>& objects, const Physics::Ray& ray);
}
