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
	Count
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

//インスペクターでアイテム分類を選択するための表示名
inline constexpr const char* ITEM_TYPE_NAMES[] =
{
	"Key",
	"Tool",
	"Healing",
	"Lure",
	"Weapon",
	"Quest",
	"Other"
};

//分類を追加した際に表示名の追加漏れをコンパイル時に検出する
static_assert(
	(sizeof(ITEM_TYPE_NAMES) / sizeof(ITEM_TYPE_NAMES[0])) ==
	static_cast<int>(ItemType::Count));
