#pragma once

#include <SimpleMath.h>

class GameObject;

//アイテムの用途を表す分類
enum class ItemType
{
	Key,
	Tool,
	Healing,
	Lure,
	Weapon,
	Quest,
	Other,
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
