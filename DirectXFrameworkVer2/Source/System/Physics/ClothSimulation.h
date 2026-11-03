#pragma once
#include <SimpleMath.h>
#include <vector>

/**
 * @brief 粒子とバネで布の動きを計算する（質点バネモデル）
 *
 * 描画に依存せず、座標はすべて与えられた頂点と同じローカル空間で扱う。
 * 最も高い段の粒子をレールに固定された点として動かさない。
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
		float mass = 1.0f;				// 粒子1個の質量
		float gravity = 10.0f;			// 重力加速度
		DirectX::SimpleMath::Vector3 windDirection = DirectX::SimpleMath::Vector3(0.0f, 0.0f, -1.0f);	// 風の向き
		float windStrength = 6.0f;		// 風の速さ。布との相対速度が面を押す力になる
		float gustStrength = 0.8f;		// 突風の強弱の深さ。0で一定の風、1で風の止まる時間ができる
		float gustFrequency = 0.15f;	// 突風の頻度（毎秒）
		float turbulence = 0.5f;		// 場所による風のむら。大きいほど布が細かく波打つ
		bool useWall = true;			// 布の裏側の壁を使うか
		float wallDistance = 0.6f;		// 原点から+Z方向の壁までの距離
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
		int particleA = 0;			// 一端の粒子番号（mParticlesの添字）
		int particleB = 0;			// もう一端の粒子番号（mParticlesの添字）
		float restLength = 0.0f;	// 自然長。ひだを保つよう初期形状の距離を使う
		bool isBend = false;		// 1つ飛ばしのバネか
	};

	/**
	 * @brief 同じ位置の頂点を1つの粒子にまとめ、格子状に並べてバネを作る
	 * @param vertexPositions モデルの全頂点の位置。面の角ごとに頂点が分かれていてもよい
	 * @param vertexToParticle 各頂点が対応する粒子番号の出力先
	 * @return 同じ列数の段が2段以上並ぶ格子を作れた場合true
	 */
	bool Build(const std::vector<DirectX::SimpleMath::Vector3>& vertexPositions, std::vector<int>& vertexToParticle);
	/** @brief 全粒子をモデルの形へ戻し、速度と経過時間を消す */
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
	 * @brief 隣の粒子から、ひだの凹凸をならした布全体の向きを求める
	 * @param particleIndex 粒子番号
	 * @return 布の表側を向く単位ベクトル
	 */
	DirectX::SimpleMath::Vector3 CalculateNormal(int particleIndex) const;
	/**
	 * @brief モデルの形のときの布全体の向きを返す
	 * @param particleIndex 粒子番号
	 * @return 布の表側を向く単位ベクトル
	 */
	const DirectX::SimpleMath::Vector3& GetRestNormal(int particleIndex) const { return mRestNormals[particleIndex]; }

	/**
	 * @brief バネの硬さと質量から、発散しない計算の刻みを求める
	 * @param settings 布の調整値
	 * @return 刻みの秒数
	 */
	static float CalculateTimeStep(const Settings& settings);
	/**
	 * @brief 周期の合わない波を重ね、静かな時間のあとに強まる風の倍率を求める
	 * @param time 経過秒
	 * @param frequency 突風の頻度（毎秒）
	 * @param gustStrength 強弱の深さ
	 * @param phase 位相
	 * @return 0から1の倍率
	 */
	static float CalculateGust(double time, float frequency, float gustStrength, float phase);

private:
	/**
	 * @brief 1刻み分の力を求めて粒子を動かす
	 * @param timeStep 刻みの秒数
	 * @param settings 布と風の調整値
	 */
	void StepOnce(float timeStep, const Settings& settings);
	/** @brief 粒子ごとの重力・空気抵抗・風を合力へ加える @param settings 布と風の調整値 */
	void ApplyParticleForces(const Settings& settings);
	/** @brief 全てのバネの力を両端の粒子の合力へ加える @param settings 布の調整値 */
	void ApplySpringForces(const Settings& settings);
	/** @brief 値が壊れていれば、暴れた形を見せないようモデルの形へ戻す */
	void RecoverIfBroken();

	// 格子状に並べた粒子。上の段から順に、各段をX座標の小さい順に並べるので、row * mColumnCount + columnの位置に入る。
	std::vector<Particle> mParticles;
	// 粒子間のバネ。伸びとつぶれを抑える縦横・斜めのバネと、折れ曲がりを抑える1つ飛ばしのバネをまとめて持つ。
	std::vector<Spring> mSprings;
	// モデルの形のときの布全体の向き。描画側で今の向きとの差だけを法線へ足し、モデルのひだの陰影を残すために持つ。
	std::vector<DirectX::SimpleMath::Vector3> mRestNormals;
	int mRowCount = 0;			// 格子の段数。0段目がレールに固定される
	int mColumnCount = 0;		// 1段あたりの粒子数
	float mAccumulator = 0.0f;	// まだ計算していない端数の時間
	double mTime = 0.0;			// 風の計算に使う経過秒。長時間でも精度が落ちないようdoubleで持つ
};
