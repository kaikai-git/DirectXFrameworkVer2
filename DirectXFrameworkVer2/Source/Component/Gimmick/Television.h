#pragma once

#include "Component.h"
#include "Interact/IInteracted.h"
#include "GameObject/GameObjectReference.h"

/**
 * @brief 調べる操作でテレビの電源を切り替え、専用の画面Rendererへ状態を伝える
 */
class Television : public Component, public IInteracted
{
	DECLARE_COMPONENT(Television)

public:
	/**
	 * @brief 電源の初期状態と画面の参照を保存可能なPropertyとして登録する
	 * @param owner テレビ本体
	 * @param updateOrder 更新順序
	 */
	Television(GameObject* owner, const int& updateOrder = -10);
	/** @brief テレビが破棄された際に、この個体が鳴らしているループ音を止める */
	~Television() override;
	/** @brief 最初から点灯しているテレビでもPlay開始時に画面と音をそろえる */
	void StartRuntime() override;
	void StartEditor() override;
	void UpdateRuntime(float deltaTime) override;
	/** @brief Pause中のInspector変更も音の停止に反映する */
	void UpdateEditor(float deltaTime) override;
	/** @brief 調べる操作一回につき電源状態を一度だけ反転する */
	void OnInteracted() override;
	/**
	 * @brief イベントからの切り替えも調べる操作と同じ経路で画面と音へ反映する
	 * @param poweredOn 点灯する場合true
	 */
	void SetPoweredOn(bool poweredOn);
	bool IsPoweredOn() const { return mIsPoweredOn; }

private:
	GameObjectReference mScreenObject;
	bool mIsPoweredOn = false;
	bool mSoundStarted = false;
	/** @brief 再読込やInspectorでの変更も画面の状態と一致させる */
	void SyncScreen();
	/** @brief 電源状態が変わった時だけ、このテレビのループ音を開始・停止する */
	void SyncSound();
};
