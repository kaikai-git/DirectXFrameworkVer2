#pragma once

#include "Component.h"
#include "GameObject/GameObjectReference.h"
#include "IHoldInteracted.h"
#include "Interact/IHoldProgressTarget.h"
#include <SimpleMath.h>
#include <string>
#include <vector>

/**
 * @brief ドアを板で打ち付けて封鎖し、必要な工具を持って調べ続けると板を1枚ずつ外す
 *
 * DoorBehaviourと同じGameObjectに配置する。板はこのドアの子のGameObjectとして、枚数に合わせて自動で作る。
 * 通常のGameObjectなので、エディタで1枚ずつ位置を調整できる。
 * 手を離しても外した板と進行は保持し、続きから調べられる。
 * 残量の表示はIHoldProgressTargetを通じてHoldProgressPromptが行う。
 */
class DoorBarricade : public Component, public IHoldInteracted, public IHoldProgressTarget
{
	DECLARE_COMPONENT(DoorBarricade)

public:
	/**
	 * @brief 枚数・時間・必要な工具・板の配置をComponentのProperty一覧へ登録する
	 * @param owner 所有するGameObject。DoorBehaviourを持つドアを想定する
	 * @param updateOrder 更新順序
	 */
	DoorBarricade(GameObject* owner, const int& updateOrder = 100);

	/** @brief Play開始時に進行を初期状態へ戻し、板が残っている間はドアを動かせなくする */
	void StartRuntime() override;
	/**
	 * @brief 調べ続けられていれば進行を進める
	 * @param deltaTime シミュレーションの経過時間
	 */
	void UpdateRuntime(float deltaTime) override;
	/**
	 * @brief Edit中だけ、Inspectorで変更された枚数に合わせて板を増減する
	 * @param deltaTime 前フレームからの経過時間
	 */
	void UpdateEditor(float deltaTime) override;

	void OnInteractStart(GameObject* interactor) override;
	/**
	 * @brief 必要な工具を手に持って調べられている場合だけ、次の更新で進行を進めるよう記録する
	 * @param interactor 調べているGameObject
	 */
	void OnInteracting(GameObject* interactor) override;
	void OnInteractEnd(GameObject* interactor) override;

	bool CanHoldProgress(const GameObject* interactor) const override;
	float GetRemainingRatio() const override;
	const std::string& GetHoldPromptName() const override { return mPromptName; }

	int GetRemovedPlankCount() const { return mRemovedPlankCount; }
	bool IsCleared() const { return mIsCleared; }
	const std::vector<GameObjectReference>& GetPlanks() const { return mPlanks; }

private:
	int mPlankCount = 3;											//打ち付ける板の枚数
	float mPryDuration = 6.0f;										//すべての板を外すまでに調べ続ける秒数
	std::string mRequiredItemId = "crowbar";						//手に持っている必要があるアイテムのID
	std::string mPromptName;										//案内に表示する対象名（UTF-8）

	// 板の自動配置の設定。ドアのローカル座標で指定する
	DirectX::SimpleMath::Vector3 mPlankLayoutCenter = { 1.93f, 3.6f, -0.106f };	//板を並べる範囲の中心。Zの符号で打ち付ける面が決まる
	float mPlankLayoutHeight = 3.6f;								//板を並べる範囲の高さ
	float mPlankTiltDegrees = 5.0f;									//1枚ごとに左右へ交互に傾ける角度

	std::vector<GameObjectReference> mPlanks;						//打ち付けている板。先頭から順に外す
	bool mHasPlankCreationFailed = false;							//板の生成に失敗したか。エラーを毎フレーム出さないために使う

	float mElapsedTime = 0.0f;										//調べ続けた累計秒数。手を離しても戻さない
	int mRemovedPlankCount = 0;										//外した板の枚数
	bool mIsCleared = false;										//すべての板が外れたか
	bool mIsHoldRequested = false;									//OnInteractingで調べられ、次の更新で進行を進めるか

	/** @brief 階層から消えた板の参照を外し、設定した枚数になるよう板を作成・破棄する */
	void SyncPlanks();
	/**
	 * @brief 板のプレハブからドアの子となる板を作成する
	 * @return 作成した板。作成できなければnullptr
	 */
	GameObject* CreatePlank();
	/**
	 * @brief 板を指定の範囲へ等間隔に並べ直す
	 * @param planks 上から順に並べる板
	 */
	void ArrangePlanks(const std::vector<GameObject*>& planks);
	/** @brief 調べ続けた時間を進め、到達した枚数まで板を外す @param deltaTime シミュレーションの経過時間 */
	void AdvanceProgress(float deltaTime);
	/** @brief 板を1枚外して音を鳴らす @param plank 外す板 */
	void RemovePlank(GameObject* plank);
	/**
	 * @brief 調べている相手が必要な工具を手に持っているかを判定する
	 * @param interactor 調べているGameObject
	 * @return 選択して手に持っている場合はtrue
	 */
	bool IsHoldingRequiredItem(const GameObject* interactor) const;
};
