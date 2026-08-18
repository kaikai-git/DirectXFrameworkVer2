#pragma once

//プレイヤーが調査できるオブジェクトに付けるインターフェース
class IInteracted 
{
public:
	virtual void OnInteracted() = 0;
	virtual ~IInteracted() = default;
};
