#pragma once
#include <SimpleMath.h>
#include <string>
#include <vector>

class GameObject;

/** @brief プレイヤーの耳と、経路探索の起点に使う身体の位置 */
struct SoundListener
{
	GameObject* player = nullptr;
	DirectX::SimpleMath::Vector3 position{};
	DirectX::SimpleMath::Vector3 front{ 0, 0, 1 };
	DirectX::SimpleMath::Vector3 up{ 0, 1, 0 };
};

/** @brief 音の到来方向と減衰。音量は音素材の基準音量に対する倍率 */
struct SoundPath
{
	DirectX::SimpleMath::Vector3 origin{};
	float gain = 0;
	float cutoffHz = 0; // 0はフィルターを通さない
};

/** @brief 一つの音の直接音（遮蔽時は透過音）と回折音を独立して更新する */
class SpatialSound
{
	using Vector3 = DirectX::SimpleMath::Vector3;
	Vector3 mPosition{};
	std::string mOwnerUUID;
	float mRange = 0;
	bool mFollow = false;
	float mHeight = 0;
	float mFadeTime = 0;
	float mFadeStartGain = 0;
	bool mHasBend = false;
	bool mInitialized = false;
	float mRemaining = 0;
	std::vector<Vector3> mCorners;
	SoundPath mDirect;
	SoundPath mBend;

	/**
	 * @brief 直接届かない場合に限って、通路上の曲がり角を絞り込む
	 * @param listener 現在の視点
	 * @param owner 衝突判定から除外する発生元
	 */
	void Trace(const SoundListener& listener, GameObject* owner);
	/**
	 * @brief 回折経路が切り替わるときに音量を補間し、経路が消えた後も減衰中の定位を保つ
	 * @param ear 現在の耳の位置
	 * @param deltaTime 前回の更新からの秒数
	 * @param limit 直接音との合計が見通し時の音量を超えないための上限
	 */
	void UpdateBend(const Vector3& ear, float deltaTime, float limit);
public:
	/**
	 * @brief 発音時の位置を保存し、追従音だけは後から所有者の位置を引き直す
	 * @param position 発音時の座標
	 * @param ownerUUID 発生元の識別子
	 * @param range 可聴距離
	 * @param follow 移動する発生元に追従する場合はtrue
	 * @param height 発生元の原点から発音位置までの高さ（ワールド単位）
	 */
	SpatialSound(const Vector3& position, std::string ownerUUID, float range, bool follow, float height = 0);
	/**
	 * @brief デバッグ用のカメラを除き、プレイヤーの視点を取得する
	 * @return 耳の位置と姿勢。プレイヤーがいない場合はplayerが空
	 */
	static SoundListener Listener();
	/**
	 * @brief 音源や壁の移動を反映し、二つの経路の減衰を更新する
	 * @param listener 現在の視点
	 * @param deltaTime 前回からのゲーム内経過秒数
	 */
	void Update(const SoundListener& listener, float deltaTime);
	/**
	 * @brief 距離による一次減衰。可聴距離が未設定なら等倍
	 * @param distance 音の伝播距離
	 * @param range 可聴距離
	 * @return 音量倍率
	 */
	static float Falloff(float distance, float range);
	/**
	 * @brief 見通しのある区間に絞った経路の長さと曲がり角から音量を求める
	 * @param source 発音位置
	 * @param ear 耳の位置
	 * @param corners 音源から順に並べた曲がり角
	 * @param range 可聴距離
	 * @return 回折音の音量倍率
	 */
	static float BendGain(const Vector3& source, const Vector3& ear,
		const std::vector<Vector3>& corners, float range);
	const SoundPath& Direct() const { return mDirect; }
	const SoundPath& Bend() const { return mBend; }
};
