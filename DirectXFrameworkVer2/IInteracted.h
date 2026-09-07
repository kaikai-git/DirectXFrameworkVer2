#pragma once

class GameObject;

//プレイヤーが調査できるオブジェクトに付けるインターフェース
class IInteracted 
{
public:
	virtual void OnInteracted() = 0;
	//調べた側のゲームオブジェクトが必要な処理でオーバーライドする
	virtual void OnInteracted(GameObject* interactor)
	{
		//使用者を必要としない既存実装は従来の処理をそのまま呼ぶ
		OnInteracted();
	}
	virtual ~IInteracted() = default;
};
