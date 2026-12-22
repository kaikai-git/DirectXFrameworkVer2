#pragma once
#include "Component.h"
#include "System/Debug/CameraAnimationEditor.h"
#include "GameObject/GameObjectReference.h"
#include <optional>
#include <vector>

/** @brief 敵を基準にカメラが指定時刻で到達する位置と回転を保存する */
struct CameraKeyframe
{
	float time = 0.0f;
	DirectX::SimpleMath::Vector3 position;
	DirectX::SimpleMath::Vector3 rotation;	///< Xはピッチ、Yはヨー、Zはロール（度）
};

/** @brief 敵の動作に合わせて視点を補間するため、ジャンプスケアのキーを管理する */
class CameraAnimation : public Component
{
	DECLARE_COMPONENT(CameraAnimation)

public:
	/**
	 * @brief カメラの基準となる敵とジャンプスケアのキーを登録する
	 * @param owner ゲームカメラのGameObject
	 */
	explicit CameraAnimation(GameObject* owner);
	void StartRuntime() override;
	/**
	 * @brief 実際に掴んだ敵を基準に死亡演出を開始する
	 * @param captor 掴みのクリップを再生中の敵
	 */
	void BeginCapture(GameObject& captor);
	/**
	 * @brief 敵のAnimatorが更新された後に、ジャンプスケアの視点と効果音を同期する
	 * @param deltaTime クリップ終了後もカメラを動かすための経過秒数
	 */
	void LateUpdateRuntime(float deltaTime) override;
	/**
	 * @brief 今回の再生区間に含まれる効果音を鳴らす
	 * @param previousTime 前回の再生時刻（秒）
	 * @param time 今回の再生時刻（秒）
	 */
	void PlaySounds(float previousTime, float time) const;
	/** @brief シークやPlay開始時に、このカメラが再生した演出音だけを止める */
	void StopSounds() const;
	bool IsCaptured() const { return !mCaptor.GetUUID().empty(); }
	bool IsCapturePlaying() const { return IsCaptured() && mCaptureTime < GetDuration(); }
	/** @return 掴みの演出が最後のキーに到達していればtrue */
	bool HasCaptureFinished() const { return IsCaptured() && mCaptureTime >= GetDuration(); }
	void UpdateEditor(float deltaTime) override;
	void DebugComponent() override;
	GameObject* GetEnemy() const { return mEnemy.Get(); }
	static constexpr const char* GetClipKey() { return "Warden_Jumpscare"; }
	const std::vector<CameraKeyframe>& GetKeys() const { return mKeys; }
	float GetDuration() const { return GetKeys().back().time; }
	/**
	 * @brief 指定時刻のキーをミリ秒単位で探す
	 * @param time 開始からの秒数
	 * @return 一致するキーの番号。見つからなければ未設定
	 */
	std::optional<size_t> FindKey(float time) const;
	/**
	 * @brief キーを追加するか、指定したキーを移動・編集する
	 * @param key 新しい時刻と構図
	 * @param index 変更するキーの番号。省略時は追加
	 * @return 更新後の番号。時刻が重複する場合や値が不正な場合は未設定
	 */
	std::optional<size_t> SetKey(CameraKeyframe key, std::optional<size_t> index = std::nullopt);
	/**
	 * @brief 最後の1つを残してキーを削除する
	 * @param index 削除するキーの番号
	 */
	void RemoveKey(size_t index);
	/**
	 * @brief 指定時刻のカメラの相対位置と角度を取得する
	 * @param time 開始からの秒数。キーの範囲外は端の構図を保つ
	 * @return 敵の足元を原点としたカメラのキー
	 */
	CameraKeyframe Evaluate(float time) const;
	/**
	 * @brief 敵の配置に合わせて指定時刻のビュー行列を作る
	 * @param enemy 基準となる敵のTransform
	 * @param time 開始からの秒数
	 * @return カメラのワールド行列の逆行列
	 */
	DirectX::SimpleMath::Matrix GetView(Transform& enemy, float time) const;

private:
	/**
	 * @brief 敵の縮尺を除いた座標系でカメラのワールド行列を求める
	 * @param basis 敵の回転と位置から作った行列
	 * @param time 開始からの秒数
	 * @return 指定した時刻のカメラのワールド行列
	 */
	DirectX::SimpleMath::Matrix GetCameraWorld(const DirectX::SimpleMath::Matrix& basis, float time) const;
	GameObjectReference mCaptor;
	DirectX::SimpleMath::Matrix mCaptureBasis;
	float mCaptureTime = 0.0f;
	GameObjectReference mEnemy;
	std::vector<CameraKeyframe> mKeys;
	CameraAnimationEditor mEditor{ *this };
};
