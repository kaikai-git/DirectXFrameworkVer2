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

//アイテムを使用した結果
enum class ItemUseResult
{
	Failed,       //使用条件を満たしていない
	Succeeded,    //使用に成功し、アイテムは手元に残る
	Consumed,     //使用に成功し、アイテムを消費する
	Released      //使用に成功し、アイテムをインベントリからワールドへ移す
};

//アイテム使用時に、使用者と使用対象へアクセスするための情報
struct ItemUseContext
{
	GameObject* user = nullptr;      //アイテムを使用したゲームオブジェクト
	GameObject* target = nullptr;    //プレイヤーが現在調べているゲームオブジェクト
	DirectX::SimpleMath::Vector3 useOrigin = DirectX::SimpleMath::Vector3::Zero;     //アイテムを使用するワールド座標
	DirectX::SimpleMath::Vector3 useDirection = DirectX::SimpleMath::Vector3::UnitZ; //カメラが向いているワールド方向
};
