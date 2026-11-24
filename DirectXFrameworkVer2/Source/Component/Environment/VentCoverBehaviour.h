#pragma once

#include "Component.h"
#include "Interact/IHoldInteracted.h"
#include "Interact/IHoldProgressTarget.h"
#include <string>

/**
 * @brief ダクトの開口をふさぐ通気口のカバー。調べ続けると外れ、ダクトを通れるようにする
 */
class VentCoverBehaviour : public Component, public IHoldInteracted, public IHoldProgressTarget
{
	DECLARE_COMPONENT(VentCoverBehaviour)

public:
	/**
	 * @brief 外すまでの時間・必要な工具・案内名をComponentのProperty一覧へ登録する
	 * @param owner 所有するGameObject。カバーのMeshRendererとBoxColliderを持つ想定
	 * @param updateOrder 更新順序
	 */
	VentCoverBehaviour(GameObject* owner, int updateOrder = 100);
	/** @brief 外している途中でシーンが破棄されても、ループする作業音を残さないよう停止する */
	~VentCoverBehaviour() override;

	/** @brief Play開始時に進行を初期状態へ戻し、調査レイの対象レイヤーへ登録する */
	void StartRuntime() override;

	void UpdateRuntime(float deltaTime) override;

	void OnInteractStart(GameObject* interactor) override;
	/**
	 * @brief 外せる条件を満たして調べられている場合だけ、次の更新で進行を進めるよう記録する
	 * @param interactor 調べているGameObject
	 */
	void OnInteracting(GameObject* interactor) override;
	void OnInteractEnd(GameObject* interactor) override;

	bool CanHoldProgress(const GameObject* interactor) const override;
	float GetRemainingRatio() const override;
	const std::string& GetHoldPromptName() const override { return mPromptName; }

	bool IsRemoved() const { return mIsRemoved; }

private:
	float mRemoveDuration = 3.0f;					//外れるまでに調べ続ける秒数
	std::string mRequiredItemId;					//手に持っている必要があるアイテムのID。空なら素手で外せる
	std::string mPromptName;						//案内に表示する対象名（UTF-8）

	float mElapsedTime = 0.0f;						//調べ続けた累計秒数。手を離しても戻さない
	bool mIsRemoved = false;						//カバーが外れたか
	bool mIsHoldRequested = false;					//OnInteractingで調べられ、次の更新で進行を進めるか
	bool mIsRemoveSoundPlaying = false;				//外している間の作業音を鳴らしているか

	/**
	 * @brief 外している間の作業音を、状態が変わった時だけ再生・停止する
	 * @param shouldPlay 作業音を鳴らすべき場合はtrue
	 */
	void SetRemoveSoundPlaying(bool shouldPlay);

	/**
	 * @brief 調べている相手が必要な工具を手に持っているかを判定する
	 * @param interactor 調べているGameObject
	 * @return 工具が不要か、選択して手に持っている場合はtrue
	 */
	bool IsHoldingRequiredItem(const GameObject* interactor) const;
};
