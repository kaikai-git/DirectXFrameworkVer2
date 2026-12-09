#pragma once

#include "Component.h"
#include "Component/Property/EnumUtility.h"
#include "IPoseModifier.h"
#include "LimbIKTypes.h"
#include <array>
#include <cstdint>
#include <optional>
#include <string>

/** @brief 左右どちらか一方の腕を担当し、採用した IK リクエストの目標に手先が近づくよう腕のボーンのトランスフォームを補正する */
class LimbIK : public Component, public IPoseModifier
{
	DECLARE_COMPONENT(LimbIK)

public:
	/**
	 * @brief 受け持つ腕、手先の位置と向き、届く割合、切り替え時間を Inspector と保存に登録する
	 * @param owner 腕を補正する GameObject
	 */
	explicit LimbIK(GameObject* owner);

	/**
	 * @brief このフレームで使う腕の IK リクエストを受け付ける
	 * @param request 基準から見た手先の目標または手首のずれと、補正の強さ・優先度・指定元
	 */
	void Request(const LimbIKRequest& request);

	/**
	 * @brief 所有者のコンポーネントから指定された腕の LimbIK を探す
	 * @param owner 腕を持つ GameObject
	 * @param role 探す腕
	 * @return 並び順で最初の LimbIK。指定の腕が無ければ nullptr
	 */
	static LimbIK* Find(const GameObject& owner, LimbRole role);

	/**
	 * @brief 最終ポーズでの手先の位置と向きをワールド行列で取得する
	 * @param effectorWorld 手先のワールド行列の格納先
	 * @return この腕の手のボーンと最終ポーズから行列を取得できた場合は true
	 */
	bool TryGetEffectorWorldMatrix(DirectX::SimpleMath::Matrix& effectorWorld) const;

	/** @return 最後に採用した手の目標の優先度。目標が無ければ空 */
	std::optional<LimbIKPriority> GetActivePriority() const;
	/** @return 担当する腕を区別できる、左腕または右腕の見出し */
	const char* GetInspectorTitle() const override;

	int GetPoseModifierOrder() const override { return LimbIKPoseModifierOrder; }
	void ModifyPose(PoseModifierContext& context) override;
	void DebugComponent() override;

private:
	/** @brief ポーズの補正で使うため、IK リクエストを受け付けたフレーム番号と指定元の情報とともに記録する */
	struct Submission
	{
		LimbIKRequest request;	///< 受け付けた目標と補正の強さ。指定元はIDと名前で記録する
		std::uint64_t frame = 0;	///< IK リクエストを受け付けた描画フレーム番号
		std::uintptr_t requesterID = 0;	///< 目標を指定したコンポーネントが同じかを比べるための値
		std::string requesterName;	///< Inspector に表示する、目標を指定したコンポーネントの名前
	};

	/** @brief 同じ組の競合が続く間の警告を一度に抑えるため、競合したコンポーネントのIDと最後に競合したフレーム番号を記録する */
	struct Conflict
	{
		std::uintptr_t first = 0;	///< 同じ優先度で競合したコンポーネントのIDのうち、小さい方
		std::uintptr_t second = 0;	///< 同じ優先度で競合したコンポーネントのIDのうち、大きい方
		std::uint64_t frame = 0;	///< 最後にこの組が競合したフレーム番号
	};

	/** @brief 手首の補正と手先の位置の換算に使うため、ワールド空間での手の配置をまとめる */
	struct HandPose
	{
		DirectX::SimpleMath::Vector3 position;	///< ワールド空間の手首の位置
		std::optional<DirectX::SimpleMath::Quaternion> rotation;	///< 指定する回転。空の場合はクリップの向き
		DirectX::SimpleMath::Vector3 scale = DirectX::SimpleMath::Vector3::One;	///< 手のボーン基準の距離をワールド空間の距離へ換算する倍率
	};

	/**
	 * @brief ワールド空間の手首の行列から位置と回転を取得する
	 * @param handToWorld 手首からワールドへの変換
	 * @return 手首の位置と、行列から分解できた場合は回転とスケール
	 */
	static HandPose ReadHandPose(DirectX::SimpleMath::Matrix handToWorld);

	/**
	 * @brief 基準の現在の配置と補正の強さから、腕の IK に渡す手首の目標をワールド空間で求める
	 * @param request ポーズの補正に使う目標と補正の強さ
	 * @param clipHand 計算中のクリップでの手首の位置、向き、スケール
	 * @return ワールド空間の目標。目標の計算に必要な基準や手の向きを取得できなければ空
	 */
	std::optional<HandPose> ResolveTarget(const LimbIKRequest& request, const HandPose& clipHand) const;

	/** @return 手のボーンを基準にした、手先の向き */
	DirectX::SimpleMath::Quaternion GetEffectorLocalRotation() const;

	LimbRole mRole = LimbRole::LeftArm;	///< 左右どちらの腕を補正するか
	DirectX::SimpleMath::Vector3 mEffectorPosition = DirectX::SimpleMath::Vector3::Zero;	///< 手のボーンから見た、目標に合わせる手先の位置
	DirectX::SimpleMath::Vector3 mEffectorRotation = DirectX::SimpleMath::Vector3::Zero;	///< 手のボーンから見た、目標に合わせる手先の向き（度）
	float mMaxReachRatio = 0.97f;	///< 腕全体の長さのうち伸ばせる割合
	float mSwitchBlendTime = 0.15f;	///< 目標の指定元が替わるときや、手首をクリップのポーズに戻すときの補間時間（秒）
	std::array<std::optional<Submission>, EnumUtility::GetCount<LimbIKPriority>()> mPendingRequests;	///< 優先度ごとに最後に受け付けた IK リクエスト
	std::array<std::optional<Conflict>, EnumUtility::GetCount<LimbIKPriority>()> mConflicts;	///< 優先度ごとの最後の警告対象
	std::optional<Submission> mActiveRequest;	///< 最後に採用した IK リクエスト。Pause 中は基準の現在の位置と向きから目標を計算し直す
	std::optional<HandPose> mLastHandPose;	///< 前回の最終ポーズでの手首。リクエスト切り替え時の補間開始点に使う
	std::optional<HandPose> mBlendFrom;	///< 補間中の手首の開始位置と向き
	float mBlendElapsed = 0.0f;	///< 補間を始めてからの経過秒数
	bool mIsPreviewEnabled = false;	///< Inspector のプレビュー値を適用するか
	DirectX::SimpleMath::Vector3 mPreviewWristOffset = DirectX::SimpleMath::Vector3::Zero;	///< プレビュー表示の手首のずれ
	float mPreviewWeight = 1.0f;	///< プレビュー表示の補正の強さ
};
