#pragma once

#include <SimpleMath.h>

class GameObject;

/**
 * @brief アイテムの使用方法を判定するため、鍵や道具などの用途を区別する
 * @details シーンとPrefabに保存された種別を維持するため、削除した種別の番号2は空けておく。
 */
enum class ItemType
{
	Key = 0,    ///< 錠を開ける鍵
	Tool = 1,   ///< ライターなどの道具
	Lure = 3,   ///< 敵の注意を引くためのアイテム
	Weapon = 4, ///< 攻撃に使う武器
	Quest = 5,  ///< ゲームの進行に必要なアイテム
	Other = 6,  ///< 上記に該当しないアイテム
};

/** @brief 使用後のスロットを更新するため、使用の成否とアイテムを手放したかどうかを区別する */
enum class ItemUseResult
{
	Failed,    ///< アイテムを使用できなかった
	Succeeded, ///< 使用に成功し、引き続き所持する
	Released   ///< 投擲などでアイテムをワールドに戻し、所持を解除する
};

/** @brief アイテムの使用処理に渡す使用者とワールド空間での位置・方向をまとめる */
struct ItemUseContext
{
	GameObject* user = nullptr;      //アイテムを使用したゲームオブジェクト
	DirectX::SimpleMath::Vector3 useOrigin = DirectX::SimpleMath::Vector3::Zero;     //アイテムを使用するワールド座標
	DirectX::SimpleMath::Vector3 useDirection = DirectX::SimpleMath::Vector3::UnitZ; //カメラが向いているワールド方向
};
