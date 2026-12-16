#pragma once

#include "Component.h"
#include "IPoseModifier.h"
#include <array>
#include <bitset>
#include <cstdint>
#include <optional>

enum class LimbRole;

/**
 * @brief 片手の指を握る強さに応じて曲げるポーズ補正
 *
 * 各節のローカル回転を補正し、手首から先の指だけに反映する。
 */
class FingerCurl : public Component, public IPoseModifier
{
	DECLARE_COMPONENT(FingerCurl)

public:
	explicit FingerCurl(GameObject* owner);

	/**
	 * @brief このフレームに指を曲げる強さを指定する
	 * @param strength 握る強さ。0で補正なし、1で設定した最大角度まで曲げる
	 */
	void SubmitGripCurl(float strength);

	/**
	 * @brief 同じ GameObject から指定の手に対応する FingerCurl を取得する
	 * @param owner コンポーネントを探す GameObject
	 * @param role 左手または右手
	 * @return 該当する最初の FingerCurl。なければ nullptr
	 */
	static FingerCurl* Find(const GameObject& owner, LimbRole role);

	int GetPoseModifierOrder() const override { return FingerCurlPoseModifierOrder; }
	void ModifyPose(PoseModifierContext& context) override;
	void DebugComponent() override;

private:
	/** @brief 1本の指を曲げるときの回転軸と、3節それぞれの設定 */
	struct FingerSettings
	{
		DirectX::SimpleMath::Vector3 localAxis;		///< 各節のボーンのローカル座標で指定する共通の回転軸
		DirectX::SimpleMath::Vector3 maxAngles;		///< 付け根・中間・先端の最大角度（度）
	};

	/** @brief 受け付けた握る強さを次のフレームへ持ち越さないための記録 */
	struct Submission
	{
		std::uint64_t frame;	///< 強さが指定されたフレーム番号
		float strength;		///< 指定された握る強さ（0～1）
	};

	/**
	 * @brief このポーズに使う握る強さを更新する
	 * @param context ポーズを計算している状態と経過時間
	 */
	void UpdateStrength(const PoseModifierContext& context);

	LimbRole mRole;				///< 補正する手の左右
	std::array<FingerSettings, 5> mFingers;	///< 親指から小指までの軸と最大角度
	float mSwitchBlendTime = 0.15f;			///< 握る強さを切り替えるまでのゲーム内の秒数
	std::optional<Submission> mPending;		///< 次のポーズ計算で使う握る強さ
	std::optional<std::uint64_t> mEvaluatedRuntimeFrame;	///< 最後に強さを更新したゲームのフレーム番号
	float mStrength = 0.0f;					///< 現在ポーズへ適用している強さ
	float mBlendFrom = 0.0f;				///< 切り替えを始めたときの強さ
	float mTargetStrength = 0.0f;			///< 切り替え後の強さ
	float mBlendElapsed = 0.0f;				///< 握る強さを切り替え始めてからのゲーム内の秒数
	std::bitset<15> mMissingRoles;			///< 直近のポーズで手の下に解決できなかった指の役割
	bool mWarnedMissingRoles = false;		///< 未解決の役割についてログを出したか
	bool mIsPreviewEnabled = false;			///< エディターのポーズだけに試しの強さを使うか
	float mPreviewStrength = 0.0f;			///< エディターで一時的に試す強さ（0～1）
};
