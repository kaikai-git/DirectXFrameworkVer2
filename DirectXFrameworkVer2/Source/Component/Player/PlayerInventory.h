#pragma once

#include "Component.h"
#include "System/Animation/HandMotion.h"
#include "GameObject/GameObjectReference.h"
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

class ItemComponent;
class LighterItem;
class PlayerDetector;
class Transform;
enum class LimbRole;

/**
 * @brief 右手のアイテムスロットと左手のライターの取得・所持・使用を管理する
 */
class PlayerInventory : public Component
{
	DECLARE_COMPONENT(PlayerInventory)

private:
	/** @brief 使用時刻までの再生と一度だけの使用を管理するため、開始時の定義・対象・経過時間を保持する */
	struct ActiveHandMotion
	{
		HandMotionDefinition definition; ///< 再生途中の設定変更を受けない定義の写し
		GameObjectReference item; ///< 動きを開始したアイテム
		float elapsed = 0.0f; ///< カーブ適用前の経過秒数
		std::optional<float> previousElapsed; ///< 前回の経過秒数。開始時は空
		std::optional<std::uint64_t> updateFrame; ///< 同一フレームの二重進行を防ぐ番号
		bool usePending = false; ///< 最終ポーズの配置後に一度だけ使うか
	};
	std::optional<ActiveHandMotion> mActiveHandMotion; ///< 実行中だけの手の動き。保存対象から除く

	/** @brief 持ち替え・破棄・所持解除で無効になった手の動きを取り消す @return 有効な動きが残っていれば true */
	bool ValidateHandMotion();
	/** @brief 手のモーションをフレームごとに進め、使用時刻を通過したらそのポーズで待つ */
	void UpdateHandMotion();
	/** @brief 最終ポーズの手に瓶を置いた後、予約された使用を一度だけ行う */
	void UseHandMotionItem();

	std::vector<GameObjectReference> mSlots;       //各スロットが参照するアイテムのゲームオブジェクト
	std::vector<std::string> mLoadedSlotUUIDs;    //全オブジェクトの読み込み完了後に解決するスロットUUID
	GameObjectReference mLighter;                 //左手に持つライターの参照。右手のスロットとは別に保存する
	GameObjectReference mHoldAnchorReference;     //手持ちアイテムを追従させるカメラの参照
	std::size_t mSelectedSlot = 0;                //現在選択しているスロット番号
	int mCapacity = 6;                            //インベントリの最大スロット数
	std::optional<std::uint64_t> mInputFrame;       //所持品の操作入力を処理済みのフレーム番号
	std::string_view mLeftHeldPoseWarning;        //左手の配置で最後に出した警告
	std::string_view mRightHeldPoseWarning;       //右手の配置で最後に出した警告

	/**
	 * @brief 手持ち表示の親となるTransformを取得し、参照が未設定ならプレイヤーの子からカメラを探す
	 * @return 手持ち表示の親となるTransform。取得できなければnullptr
	 */
	Transform* ResolveHoldAnchor();
	//ホイールと十字キーの入力から、選択スロットを動かす方向を求める
	int ReadSlotSelectionDirection() const;
	//指定したスロットが参照しているItemComponentを取得する
	ItemComponent* GetItemAt(std::size_t slotIndex) const;
	//参照先が存在しない最初の空きスロットを探す
	int FindFirstFreeSlot() const;
	//選択中だけ表示する状態を右手のスロットに入っているアイテムへ反映する
	void ApplySelection();
	/**
	 * @brief 左手が空いていればライターを取得し、すぐに手元へ表示する
	 * @param lighter 拾おうとしているライター
	 * @return 左手に追加できた場合は true
	 */
	bool TryAddLighter(LighterItem& lighter);
	/**
	 * @brief 右手の空きスロットへアイテムを追加し、そのスロットを選択する
	 * @param item 拾おうとしているアイテム
	 * @return 右手のスロットに追加できた場合は true
	 */
	bool TryAddToSlot(ItemComponent& item);
	/** @return 左手の参照先が有効なライターならそのコンポーネント。それ以外は nullptr */
	LighterItem* GetLighter() const;
	/** @brief 消えたか無効になったライターを左手の所持状態から外す */
	void RemoveUnavailableLighter();
	/** @brief 点火・消火の入力を左手のライターへ渡す */
	void UpdateLighterInput();
	/** @brief 構えボタンと選択状態を、所持する瓶の構え・予測線へ反映する */
	void UpdateItemAim();
	/** @brief 左右の持ち物から手先の目標と指の握りの強さを渡す */
	void UpdateHandRequests();
	/**
	 * @brief 持ち物に設定された手先の目標を、指定された腕の LimbIK に渡す
	 * @param item 手に持っているアイテム。空いている手の場合は nullptr
	 * @param role 持ち物を持つ腕
	 */
	void RequestHandPose(const ItemComponent* item, LimbRole role);
	/**
	 * @brief グリップポイントのある持ち物に設定された握りの強さを、指定された手の FingerCurl に渡す
	 * @param item 手に持っているアイテム。手が空いている場合は nullptr
	 * @param role 持ち物を持つ腕
	 */
	void RequestFingerCurl(const ItemComponent* item, LimbRole role);
	/** @brief 左右の最終ポーズに合わせてそれぞれの持ち物を配置する */
	void PlaceHeldItems();
	/**
	 * @brief 持ち物を指定した手先に合わせ、最終ポーズを取得できない場合は手先の目標に合わせる
	 * @param item 手に持っているアイテム。空いている手の場合は nullptr
	 * @param role 持ち物を持つ腕
	 * @param previousWarning 同じ警告の繰り返しを防ぐために腕ごとに記録する直前の警告
	 */
	void PlaceHeldItem(const ItemComponent* item, LimbRole role, std::string_view& previousWarning);
	/**
	 * @brief 空きスロットを飛ばして次の所持アイテムへ切り替える
	 * @param direction 負なら前、正なら次のスロットへ進む
	 */
	void SelectNextOccupiedSlot(int direction);
	//選択アイテムの参照を外し、必要に応じてゲームオブジェクトも破棄する
	void RemoveSelectedItem(bool destroyItem);

public:
	PlayerInventory(GameObject* owner, int updateOrder = 15);

	void StartRuntime() override;
	void UpdateRuntime() override;
	void UpdateUnscaled() override;
	void UpdateEditor(float deltaTime) override;
	void LateUpdateRuntime(float deltaTime) override;
	void LateUpdateEditor(float deltaTime) override;
	/**
	 * @brief ライターは左手、それ以外のアイテムは右手の空きスロットへ取得する
	 * @param item 拾おうとしているアイテム
	 * @return 取得できた場合は true
	 */
	bool TryAddItem(ItemComponent* item);
	//指定したスロットを選択する
	bool SelectSlot(std::size_t slotIndex);
	/**
	 * @brief 選択中のアイテムを使用し、手のモーションがあれば先に再生を始める
	 * @return 即時の使用またはモーションの開始に成功した場合は true
	 */
	bool UseSelectedItem();

	ItemComponent* GetSelectedItem() const;
	std::size_t GetSelectedSlot() const { return mSelectedSlot; }
	int GetCapacity() const { return mCapacity; }
	int GetItemCount() const;
	bool IsFull() const { return GetItemCount() >= mCapacity; }

	void DebugComponent() override;
	void LoadComponent(const nlohmann::json& compJson) override;
	nlohmann::json SaveComponent() override;
};
