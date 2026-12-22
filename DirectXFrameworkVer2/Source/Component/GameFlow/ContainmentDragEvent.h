#pragma once

#include "Component.h"
#include "GameObject/GameObjectReference.h"

/** @brief 廊下に入ったプレイヤーの視線を誘導し、監禁部屋から敵が女性を引きずっていく演出を一度だけ再生する */
class ContainmentDragEvent : public Component
{
	DECLARE_COMPONENT(ContainmentDragEvent)

public:
	/**
	 * @brief 演出に使う人物と扉、注視点と再生時間をInspectorに登録する
	 * @param owner 進入判定用のBoxColliderを持つGameObject
	 */
	explicit ContainmentDragEvent(GameObject* owner);
	void UpdateRuntime() override;

private:
	/** @brief 進入判定と操作状態を確認し、演出を開始できた場合にtrueを返す
	 * @return 操作を止めて演出用の人物を表示したか
	 */
	bool TryBegin();
	/**
	 * @brief 人物の移動と扉の開閉に合わせて一人称カメラを注視点へ向ける
	 * @param progress 演出の進行度（0～1）
	 */
	void ApplyPose(float progress);
	/** @brief 演出終了時の視線を保って操作を再開し、通常の敵と扉の状態を復元する */
	void Finish();

	GameObjectReference mPlayer;	///< 進入を判定するプレイヤー
	GameObjectReference mCamera;	///< プレイヤー直下の一人称カメラ
	GameObjectReference mEnemy;	///< 演出中に休止する通常の敵
	GameObjectReference mWarden;	///< 演出用の敵。配置位置から移動を始める
	GameObjectReference mWoman;	///< 足首を引かれる女性
	GameObjectReference mHuddledWoman;	///< 演出開始時に取り除く監禁部屋の女性
	GameObjectReference mSinkBody;	///< 演出を最後まで再生した後にシンクに残す女性
	GameObjectReference mDoor;	///< 監禁部屋の扉
	GameObjectReference mBolts;	///< 扉と一緒に移動するかんぬき
	DirectX::SimpleMath::Vector3 mFocus;	///< カメラが向くワールド座標
	DirectX::SimpleMath::Vector3 mTravel;	///< 2人に共通のワールド移動量
	DirectX::SimpleMath::Vector3 mDoorSlide;	///< 扉の親から見た開閉の移動量
	float mDuration = 6.0f;	///< 演出全体の秒数
	float mElapsed = 0.0f;	///< 開始からのゲーム内経過秒数
	bool mPlaying = false;	///< 操作と視線を演出が制御しているか
	bool mFinished = false;	///< 再進入で繰り返さないための完了フラグ
	bool mEnemyWasActive = false;	///< 通常の敵を再開するか
	bool mDetectorWasEnabled = false;	///< 調べる操作を再開するか
	bool mInventoryWasEnabled = false;	///< 持ち物操作を再開するか
	bool mMarkerWasEnabled = false;	///< アイテムの目印を再表示するか
	DirectX::SimpleMath::Quaternion mPlayerRotation;	///< 開始時のプレイヤーの向き
	DirectX::SimpleMath::Quaternion mCameraRotation;	///< 開始時のカメラの傾き
	DirectX::SimpleMath::Vector3 mWardenStart;	///< 敵の開始位置
	DirectX::SimpleMath::Vector3 mWomanStart;	///< 女性の開始位置
	DirectX::SimpleMath::Vector3 mClosedDoor;	///< 閉じた扉のローカル位置
	DirectX::SimpleMath::Vector3 mClosedBolts;	///< 閉じた扉のかんぬきのローカル位置
};
