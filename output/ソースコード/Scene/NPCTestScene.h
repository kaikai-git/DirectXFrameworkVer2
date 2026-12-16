#pragma once
#include "Scene.h"

/**
 * @brief 敵AIの挙動を確かめるためのシーン
 *
 * AlphaSceneと同じステージとNavMeshを使い、起き上がり演出と建物の屋根、画面に重なるUIを外している（ワールド空間のオブジェクトは残す）。
 * Play開始直後から操作でき、F2でPauseしてシーンカメラから屋内の敵の動きや、エリア認識のヒートマップを見下ろして確かめられる。
 * ゲームオーバーとゲームクリアの画面も無いため、死亡や脱出をしても自動では切り替わらない。確認を終えるときはStopする。
 * NavMeshはAlphaSceneと同じファイルを読むため、このシーンで焼き直すとAlphaSceneのNavMeshも変わる。
 */
class NPCTestScene : public Scene
{
public:
	/** @brief プレイヤーを操作するためゲーム操作用の入力へ切り替え、NPCTestScene用のシーンデータを指定する */
	NPCTestScene();
};
