#pragma once
#include <SimpleMath.h>
#include <vector>

/**
 * @brief パーティクルとバネで布の動きを計算する（質点バネモデル）
 *
 * 描画に依存せず、座標はすべて与えられた頂点と同じローカル空間で扱う。
 * 最も高い段のパーティクルをレールに固定された点として動かさない。
 */
class ClothSimulation
{
public:
	/** @brief 布と風の調整値。単位はすべてローカル空間の長さと秒 */
	struct Settings
	{
		float stiffness = 1500.0f;		// 縦横と斜めのバネの硬さ。布の伸びにくさを決める
		float bendStiffness = 200.0f;	// 1つ飛ばしのバネの硬さ。折れ曲がりにくさとひだの保ちやすさを決める
		float damping = 0.8f;			// 速度に比例する空気抵抗。大きいほど揺れがすぐ収まる
		float mass = 1.0f;				// パーティクル1個の質量
		float gravity = 10.0f;			// 重力加速度
		DirectX::SimpleMath::Vector3 windDirection = DirectX::SimpleMath::Vector3(0.0f, 0.0f, -1.0f);	// 風の向き
		float windStrength = 3.0f;		// 風の速さ。布との相対速度が面を押す力になる
		float turbulence = 0.5f;		// 場所による風のむら。大きいほど布が細かく波打つ
		float phase = 0.0f;				// 同じ設定の布が同じ動きにならないようにずらす位相
	};

	struct Particle
	{
		DirectX::SimpleMath::Vector3 position;	// 現在の位置
		DirectX::SimpleMath::Vector3 velocity;	// 現在の速度
		DirectX::SimpleMath::Vector3 force;		// この刻みの合力
		DirectX::SimpleMath::Vector3 rest;		// モデルの形そのままの位置
		bool isPinned = false;					// レールに固定されているか
	};

	struct Spring
	{
		int particleA = 0;			// 一端のパーティクル番号（mParticlesの添字）
		int particleB = 0;			// もう一端のパーティクル番号（mParticlesの添字）
		float restLength = 0.0f;	// 自然長。ひだを保つよう初期形状の距離を使う
		bool isBend = false;		// 1つ飛ばしのバネか
	};

	/**
	 * @brief 同じ位置の頂点を1つのパーティクルにまとめ、格子状に並べてバネを作る
	 * @param vertexPositions モデルの全頂点の位置。面の角ごとに頂点が分かれていてもよい
	 * @param vertexToParticle 各頂点が対応するパーティクル番号の出力先
	 * @return 同じ列数の段が2段以上並ぶ格子を作れた場合true
	 */
	bool Build(const std::vector<DirectX::SimpleMath::Vector3>& vertexPositions, std::vector<int>& vertexToParticle);
	/** @brief 全パーティクルをモデルの形へ戻し、速度と経過時間を消す */
	void Reset();
	/**
	 * @brief 風を止めたまま時間を進め、布が重力で垂れて落ち着いた状態にする
	 * @param settings 布の調整値
	 * @param seconds 進める秒数
	 */
	void Settle(const Settings& settings, float seconds);
	/**
	 * @brief 経過時間の分だけ固定の刻みで計算を進める
	 * @param deltaTime 前回からの経過秒
	 * @param settings 布と風の調整値
	 */
	void Step(float deltaTime, const Settings& settings);

	const std::vector<Particle>& GetParticles() const { return mParticles; }
	const std::vector<Spring>& GetSprings() const { return mSprings; }
	int GetRowCount() const { return mRowCount; }
	int GetColumnCount() const { return mColumnCount; }
	bool IsBuilt() const { return !mParticles.empty(); }

	/**
	 * @brief 隣のパーティクルから、ひだの凹凸をならした布全体の向きを求める
	 * @param particleIndex パーティクル番号
	 * @return 布の表側を向く単位ベクトル
	 */
	DirectX::SimpleMath::Vector3 CalculateNormal(int particleIndex) const;
	/**
	 * @brief モデルの形のときの布全体の向きを返す
	 * @param particleIndex パーティクル番号
	 * @return 布の表側を向く単位ベクトル
	 */
	const DirectX::SimpleMath::Vector3& GetRestNormal(int particleIndex) const { return mRestNormals[particleIndex]; }

	/**
	 * @brief バネの硬さと質量から、発散しない計算の刻みを求める
	 * @param settings 布の調整値
	 * @return 刻みの秒数
	 */
	static float CalculateTimeStep(const Settings& settings);

private:
	/**
	 * @brief 1刻み分の力を求めてパーティクルを動かす
	 * @param timeStep 刻みの秒数
	 * @param settings 布と風の調整値
	 */
	void StepOnce(float timeStep, const Settings& settings);
	/** @brief パーティクルごとの重力・空気抵抗・風を合力へ加える @param settings 布と風の調整値 */
	void ApplyParticleForces(const Settings& settings);
	/** @brief 全てのバネの力を両端のパーティクルの合力へ加える @param settings 布の調整値 */
	void ApplySpringForces(const Settings& settings);
	/** @brief 値が壊れていれば、暴れた形を見せないようモデルの形へ戻す */
	void RecoverIfBroken();

	std::vector<Particle> mParticles;	// 上の段から、各段をXの小さい順に並べたパーティクル
	std::vector<Spring> mSprings;		// 縦横・斜め・1つ飛ばしのバネ
	std::vector<DirectX::SimpleMath::Vector3> mRestNormals;	// モデルの形のときの布の向き。法線の変化量の基準
	int mRowCount = 0;			// 格子の段数。0段目がレールに固定される
	int mColumnCount = 0;		// 1段あたりのパーティクル数
	float mAccumulator = 0.0f;	// まだ計算していない端数の時間
	double mTime = 0.0;			// 風の計算に使う経過秒。長時間でも精度が落ちないようdoubleで持つ
};
