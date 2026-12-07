#pragma once

#include "AnimationClip.h"
#include "AnimationEvent.h"
#include "SkeletalMesh.h"
#include <memory>
#include <vector>

/**
 * @brief 複数のアニメーションクリップの再生時刻と重みを管理し、混ぜ合わせた姿勢を求める
 *
 * クロスフェード中は切り替え前のクリップも再生を続け、重みだけを下げていく。
 * 補間の途中でさらに切り替えた場合も、その時点の各クリップの重みを引き継いで次の補間を始めるため、姿勢が飛ばない。
 *
 * どのクリップをいつ再生するかは決めない。それはPlayerAnimatorやEnemyAnimatorなどキャラクターごとの制御側が、
 * SkeletalMeshRenderer経由で指示する。このクラスはキャラクターやゲームの状態を知らない汎用の再生部品として保つ。
 */
class AnimationBlender
{
public:
	static constexpr size_t MaxTracks = 4;	///< 同時に混ぜるクリップの最大数。切り替えを連打されても評価の負荷が増え続けないよう制限する

	/**
	 * @brief 補間せずにクリップを切り替え、先頭から再生する
	 * @param clip 再生するクリップ。nullptrの場合はバインドポーズ
	 * @param speed このクリップだけに掛ける再生速度の倍率。Updateに渡す全体の再生速度と掛け合わせる
	 */
	void Play(std::shared_ptr<const AnimationClip> clip, float speed = 1.0f);

	/**
	 * @brief 現在の姿勢から指定秒数かけてクリップを切り替える
	 *
	 * 新しいクリップは先頭から再生する。切り替え前のクリップは補間が終わるまで、それぞれの再生速度のまま再生を続ける。
	 * @param clip 次に再生するクリップ。nullptrの場合はバインドポーズへ戻す
	 * @param duration 補間する秒数。0以下の場合はPlayと同じく即座に切り替える
	 * @param speed 次のクリップだけに掛ける再生速度の倍率
	 */
	void CrossFade(std::shared_ptr<const AnimationClip> clip, float duration, float speed = 1.0f);

	/**
	 * @brief 現在のクリップだけの再生速度の倍率を変える
	 *
	 * 補間で消えていくクリップの速度は変えない。切り替え前の動きの速さが補間の途中で変わると、足運びが乱れて見えるため。
	 * @param speed 再生速度の倍率。逆再生には対応しないため0未満は0として扱う
	 */
	void SetSpeed(float speed);

	/**
	 * @brief 再生時刻とクロスフェードの進行を進め、通過したイベントを集める
	 *
	 * 再生と停止・ループの設定は現在のクリップにだけ適用する。補間で消えていくクリップは、
	 * 切り替え直前のUpdateで使った設定のまま進める。切り替えと同時に設定を変えても、消えていく側の再生が変わらないようにするため。
	 *
	 * 通過したイベントはGetFiredEventsで取得できる。クロスフェード中、通常のイベントは最も重いクリップからだけ集め、
	 * alwaysFireのイベントは全クリップから集める。SetNormalizedTimeで飛ばした区間のイベントは集めない。
	 * @param deltaTime 経過時間（秒）
	 * @param playbackSpeed 全クリップに共通で掛ける再生速度の倍率。各クリップの時刻は、これとクリップごとの倍率を掛けた速さで進む
	 * @param isPlaying 現在のクリップの時刻を進めるか。falseでもクロスフェードは進める
	 * @param loop 現在のクリップを終端で先頭へ戻すか。falseなら終端で止める
	 */
	void Update(float deltaTime, float playbackSpeed, bool isPlaying, bool loop);

	/**
	 * @brief 現在のクリップの再生時刻を、先頭を0、終端を1とする進行率で設定する
	 *
	 * 足運びや姿勢の遷移を、時間ではなく移動距離などの外部の進行量に同期させるために使う。
	 * 飛ばした区間のイベントは発火しない。
	 * @param phase 進行率（0～1）
	 */
	void SetNormalizedTime(float phase);

	/** @return 直前のUpdateで通過したイベント。時刻順に並び、次のUpdateで入れ替わる */
	const std::vector<AnimationEventInfo>& GetFiredEvents() const { return mFiredEvents; }

	/** @return 現在のクリップの再生時刻（秒）。クリップが無い場合は0 */
	float GetTime() const;
	/** @return ためで姿勢が静止していても進む、現在のトラックのカーブ適用前の秒数 */
	float GetPlaybackTime() const;
	/** @return 現在のクリップ。再生していない場合やバインドポーズの場合はnullptr */
	const AnimationClip* GetClip() const;
	/** @return クロスフェード中か */
	bool IsCrossFading() const { return mTracks.size() > 1; }

	/** @return 混ぜているクリップの数。末尾が現在のクリップ */
	int GetTrackCount() const { return static_cast<int>(mTracks.size()); }
	/** @return 指定番号のクリップ。範囲外やバインドポーズの場合はnullptr */
	const AnimationClip* GetTrackClip(int trackIndex) const;
	/** @return 指定番号のクリップの再生時刻（秒）。範囲外では0 */
	float GetTrackTime(int trackIndex) const;
	/** @return 指定番号のクリップの現在の重み。全クリップの合計は1になる。範囲外では0 */
	float GetTrackWeight(int trackIndex) const;
	/** @return 指定番号のクリップだけに掛ける再生速度の倍率。範囲外では0 */
	float GetTrackSpeed(int trackIndex) const;
	bool HasTrackReachedEnd(int trackIndex) const;

	/**
	 * @brief 再生中の全クリップの姿勢を重みで混ぜ、ノードごとのローカル姿勢を求める
	 * @param mesh 姿勢を求めるモデル
	 * @param localPose ノード番号順のローカル姿勢の格納先
	 */
	void EvaluateLocalPose(const SkeletalMesh& mesh, std::vector<SkeletalMesh::NodeTransform>& localPose) const;

private:
	/** @brief 再生中の1つのクリップ */
	struct Track
	{
		std::shared_ptr<const AnimationClip> clip;
		float time = 0.0f;	///< 速度倍率を反映したカーブ適用前の秒数
		const TimeCurve* GetCurve() const;
		float ToClipTime(float playbackTime) const;
		float GetPoseTime() const;
		std::optional<float> soughtClipTime;	///< 逆補間の丸めで区間端や点イベントをまたがないよう、再生再開まで指定位置を保持する
		float fadeStartWeight = 0.0f;	///< 現在のクロスフェードを始めた時点の重み。現在のクリップ以外で使う
		float speed = 1.0f;		///< このクリップだけに掛ける再生速度の倍率。歩きと走りなど、クリップごとに足運びの速さを合わせるために使う
		bool isPlaying = true;
		bool loop = true;
		bool hasReachedEnd = false;	///< 終端へのシークを自然終了と区別する
		bool hasWarnedLoopRange = false;	///< このトラックのループ再生で、Hitbox区間が無視されることを一度警告したらtrue
		bool hasAdvanced = false;	///< 先頭から一度でも時刻を進めたか。進める前は、時刻0ちょうどのイベントもまだ通過していないものとして扱う
	};

	/**
	 * @brief クロスフェードの進行度を求める
	 * @return 0で補間の開始時点、1で補間の完了。補間していない場合は1
	 */
	float CalculateFadeProgress() const;

	/**
	 * @brief 再生時刻を進め、ループ設定に応じて終端で折り返すか止め、通過したイベントを集める
	 * @param track 進めるクリップ
	 * @param deltaTime 再生速度を掛けた経過時間（秒）
	 * @param weight このクリップの現在の重み。イベントの通知に含める
	 * @param isDominant このクリップが最も重いか。falseならalwaysFireのイベントだけを集める
	 */
	void AdvanceTrack(Track& track, float deltaTime, float weight, bool isDominant);

	/**
	 * @brief 再生時刻が通過した区間に入るイベントを、時刻順にmFiredEventsへ追加する
	 * @param track イベントを調べるクリップ
	 * @param startTime 区間の開始時刻（秒）。この時刻ちょうどのイベントはincludeStartがtrueの場合だけ含む
	 * @param endTime 区間の終了時刻（秒）。この時刻ちょうどのイベントを含む
	 * @param includeStart 開始時刻ちょうどのイベントを含めるか
	 * @param weight このクリップの現在の重み
	 * @param isDominant このクリップが最も重いか。falseならalwaysFireのイベントだけを集める
	 */
	void CollectPassedEvents(const Track& track, float startTime, float endTime, bool includeStart, float weight, bool isDominant);

	std::vector<Track> mTracks;	// 末尾が現在のクリップ。それより前は補間で消えていくクリップ
	std::vector<AnimationEventInfo> mFiredEvents;	// 直前のUpdateで通過したイベント。毎フレームの確保を避けるため保持する
	float mFadeDuration = 0.0f;
	float mFadeElapsed = 0.0f;
	mutable std::vector<SkeletalMesh::NodeTransform> mSamplePose;	// 2つ目以降のクリップの姿勢の作業用。毎フレームの確保を避けるため保持する
};
