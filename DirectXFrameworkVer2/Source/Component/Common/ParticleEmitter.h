#pragma once
#include "Component.h"
#include "Render/Particle/ParticleEffect.h"
#include "Render/Particle/ParticleEffectEditor.h"
#include "Render/Particle/ParticleSystem.h"
#include "GameObject/GameObjectReference.h"
#include <memory>
#include <string>

/**
 * @brief GameObjectの位置から、時間・移動距離・一定間隔のまとめ出しでパーティクルを出す汎用の発生元
 *
 * パーティクルの動きと見た目は名前で選ぶParticleEffect（assets/Data/Particle）に任せ、このComponentは
 * いつ・どこから・どの向きへ出すかだけを持つ。煙・破片・光など用途ごとに設定を作り分けて使い回す。
 * 刃が床に触れている間だけ出すといった用途ごとの条件は、Play・Stop・Emitを呼ぶ別のComponentで決める。
 * PreviewInEditを有効にするとEdit中もパーティクルを出し続け、Playせずに見た目を調整できる。
 */
class ParticleEmitter : public Component
{
	DECLARE_COMPONENT(ParticleEmitter)

public:
	/**
	 * @brief 設定値と、Inspector に表示するだけの値をプロパティとして登録し、Inspector と JSON で定義を共有する
	 * @param owner 所有するゲームオブジェクト
	 * @param updateOrder 更新順序
	 */
	ParticleEmitter(GameObject* owner, int updateOrder = 100);

	/** @brief Edit中のプレビューのパーティクルを捨て、PlayOnStartなら発生を始める */
	void StartRuntime() override;
	void UpdateRuntime() override;
	/** @brief Editの開始時に前回のパーティクルを破棄し、PauseではPlay中の状態を保つ */
	void StartEditor() override;
	/** @brief PreviewInEditが有効な間だけ、Edit中もパーティクルを出して動かす。Pause中はゲームの時間に合わせて止める */
	void UpdateEditor(float deltaTime) override;
	void DrawTransparent(Renderer* renderer) override;
	/** @brief 発生方向と発生範囲を表示し、Transformの向きとShape Radiusの調整に使えるようにする */
	void DrawDebug(Renderer* renderer) override;
	/** @brief 登録した設定に加え、パーティクル設定の選択・編集・保存と、まとめ出しのボタンを表示する */
	void DebugComponent() override;

	/** @brief 時間と移動距離による発生を始め、Burst Countのパーティクルをまとめて出す */
	void Play();
	/** @brief 新しいパーティクルの発生を止める。出ているパーティクルは寿命まで残す */
	void Stop() { mIsPlaying = false; }
	bool IsPlaying() const { return mIsPlaying; }

	/**
	 * @brief 今の位置と向きから指定数のパーティクルをまとめて出す。Playしていなくても出す
	 * @param count 出すパーティクルの数
	 */
	void Emit(int count);

	/**
	 * @brief 指定位置から、発生元の向きとエフェクト設定でパーティクルをまとめて出す
	 * @param count 出すパーティクルの数
	 * @param position 発生位置（ワールド座標）
	 */
	void EmitAt(int count, const DirectX::SimpleMath::Vector3& position);

	/** @brief 出ているパーティクルをすべて消す */
	void Clear() { mSystem.Clear(); }

	const ParticleSystem& GetParticleSystem() const { return mSystem; }
	const std::string& GetEffectName() const { return mEffectName; }
	/** @brief 使う設定を名前で変える。次の更新で読み込み、出ているパーティクルの見た目も新しい設定になる */
	void SetEffectName(const std::string& effectName) { mEffectName = effectName; }

	/**
	 * @brief 指定した位置からパーティクルを1回まとめて出し、全て消えたら自分ごと消える使い捨ての発生元を作る
	 *
	 * 割れた瓶のように、パーティクルを出したいGameObject自体がすぐ消える場面で使う。発生元にパーティクルを持たせると一緒に消えてしまうため、
	 * パーティクルだけを持つ別のGameObjectを作る。Play中に作ったGameObjectは次のシーンの更新で加わるため、パーティクルが出るのは次のフレームになる。
	 * @param effectName 使うパーティクル設定の名前
	 * @param position パーティクルを出す位置（ワールド座標）
	 * @param direction パーティクルを飛ばす向きの軸（ワールド空間）。設定のSpread Angleでばらつく
	 * @param count まとめて出すパーティクルの数
	 * @param shapeRadius 出す位置を散らす球の半径。0なら1点から出す
	 * @param floorIgnoredRoot 床を探すレイで無視するGameObject（子も含む）。プレイヤーの傷口のように、出す位置が
	 *                         そのGameObjectのColliderの内側にあると、レイが内側から当たって空中を床とみなすため指定する
	 * @return 作った発生元。シーンが無い・数が0以下の場合はnullptr
	 */
	static ParticleEmitter* SpawnBurst(
		const std::string& effectName,
		const DirectX::SimpleMath::Vector3& position,
		const DirectX::SimpleMath::Vector3& direction,
		int count,
		float shapeRadius = 0.0f,
		GameObject* floorIgnoredRoot = nullptr);

private:
	/** @brief 設定名が変わっていればParticleEffectLibraryから取得し直し、パーティクルの上限数も設定値へ合わせる */
	void EnsureEffect();

	/**
	 * @brief パーティクルを動かし、許可されていれば時間・移動距離・一定間隔の分だけ新しいパーティクルを出す
	 * @param deltaTime 経過時間
	 * @param allowEmission 新しいパーティクルを出してよいか。止めている間も出ているパーティクルは動かす
	 */
	void Simulate(float deltaTime, bool allowEmission);

	/**
	 * @brief 指定数のパーティクルを、このフレームの移動線分上と発生範囲の中へ散らして出す
	 * @param count 出すパーティクルの数
	 * @param position 今の発生元のワールド座標
	 * @param frameMove このフレームに発生元が動いた量。0なら全て今の位置から出す
	 * @param velocity 発生元の速度。Inherit Velocityを掛けてパーティクルへ引き継ぐ
	 */
	void EmitBatch(int count, const DirectX::SimpleMath::Vector3& position, const DirectX::SimpleMath::Vector3& frameMove, const DirectX::SimpleMath::Vector3& velocity);

	/**
	 * @brief 発生位置の真下の床の高さを調べる
	 * @param position 発生位置（ワールド座標）
	 * @return 床の高さ。見つからない場合はParticleSystem::NoFloor。発生位置を包んでいるColliderは床とみなさず、その下を探す
	 */
	float FindFloorHeight(const DirectX::SimpleMath::Vector3& position) const;

	/** @brief パーティクルと発生の記録を捨て、次のフレームを最初のフレームとして扱う */
	void ResetEmission();

	/**
	 * @brief もう新しいパーティクルを出さず、出したパーティクルも全て消えたかを調べる
	 * @return 一度以上パーティクルを出し、全て消え、これ以上出す設定も無い場合はtrue。設定を読み込めない場合も、パーティクルを出せないためtrue
	 */
	bool IsFinished() const;

	// 設定値
	std::string mEffectName = "Default";	//使うパーティクル設定の名前
	bool mPlayOnStart = true;			//Play開始時に発生を始めるか
	bool mPreviewInEdit = false;		//Edit中もパーティクルを出し続けるか。見た目の調整用で、ゲーム本編の発生元では無効にする
	float mRatePerSecond = 10.0f;		//1秒あたりに出すパーティクルの平均数
	float mRatePerDistance = 0.0f;		//発生元が1単位動くごとに出すパーティクルの平均数
	int mBurstCount = 0;				//Play時と一定間隔ごとにまとめて出すパーティクルの数
	float mBurstInterval = 0.0f;		//まとめて出す間隔（秒）。0ならPlay時の1回だけ
	float mShapeRadius = 0.0f;			//発生位置を散らす球の半径（ワールド単位）。0なら発生元の1点から出す
	DirectX::SimpleMath::Vector3 mDirection = DirectX::SimpleMath::Vector3::Up;	//パーティクルを飛ばす向きの軸（ローカル空間）。Transformの回転に合わせて向きを変える
	float mInheritVelocity = 0.0f;		//発生元の速度をパーティクルへ引き継ぐ割合。負の値にすると進む向きと逆へ流れる
	int mMaxParticles = 256;			//同時に存在できるパーティクルの数
	bool mDestroyWhenFinished = false;	//Play中、パーティクルを出し終えて全て消えたらGameObjectごと破棄するか。使い捨ての発生元で使う
	// 床を探すレイで無視するGameObject。SpawnBurstで作った発生元だけが使う実行時の値なので保存しない。
	// パーティクルを出すのは作った次のフレームで、その間に相手が消えても無効なポインタを使わないよう、UUIDで持つ。
	GameObjectReference mFloorIgnoredRoot;

	// 実行時の状態
	ParticleSystem mSystem;
	std::shared_ptr<ParticleEffect> mEffect;
	std::string mLoadedEffectName;		//mEffectの取得に使った名前。Inspectorで変えられたら取得し直す
	ParticleEffectEditor mEffectEditor;	//Inspectorの設定編集欄の入力状態
	bool mIsPlaying = false;			//時間と移動距離による発生を行うか
	float mEmitBudget = 0.0f;			//時間と移動距離から求めた、まだ出していないパーティクルの端数
	float mBurstTimer = 0.0f;			//前回まとめて出してからの秒数
	DirectX::SimpleMath::Vector3 mPreviousPosition = DirectX::SimpleMath::Vector3::Zero;
	bool mHasPreviousPosition = false;	//前フレームの位置があるか。無ければ移動量を求められないため、そのフレームは移動による発生を行わない
	bool mHasEmitted = false;			//一度でもパーティクルを出したか。出す前に「全て消えた」と判断して破棄しないために使う
	int mDebugParticleCount = 0;		//Inspectorで確認する、現在存在するパーティクルの数
};
