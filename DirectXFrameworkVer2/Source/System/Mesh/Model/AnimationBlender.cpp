#include "AnimationBlender.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include "Physics/MathUtility.h"

using namespace DirectX::SimpleMath;


void AnimationBlender::Play(std::shared_ptr<const AnimationClip> clip, float speed)
{
	// 再生と停止・ループの設定は直前のクリップから引き継ぎ、次のUpdateで呼び出し側の設定に置き換わる。
	Track track;
	if (!mTracks.empty())
	{
		track.isPlaying = mTracks.back().isPlaying;
		track.loop = mTracks.back().loop;
	}
	track.clip = std::move(clip);
	// 逆向きに進めるとイベントの通過判定と終端での停止が成り立たないため、逆再生は扱わない。
	track.speed = (std::max)(speed, 0.0f);

	mTracks.clear();
	mTracks.push_back(std::move(track));
	mFadeDuration = 0.0f;
	mFadeElapsed = 0.0f;
}

void AnimationBlender::CrossFade(std::shared_ptr<const AnimationClip> clip, float duration, float speed)
{
	if (duration <= 0.0f || mTracks.empty())
	{
		Play(std::move(clip), speed);
		return;
	}

	// 下で古いクリップを破棄すると末尾が別のクリップになり得るため、引き継ぐ設定を先に控える。
	const bool isPlaying = mTracks.back().isPlaying;
	const bool loop = mTracks.back().loop;

	// 今この瞬間の各クリップの重みを、新しい補間の出発点として固定する。
	// 補間の途中で切り替えても、直前と同じ重みから始まるため姿勢が飛ばない。
	std::array<float, MaxTracks> weights{};
	for (size_t trackIndex = 0; trackIndex < mTracks.size(); ++trackIndex)
	{
		weights[trackIndex] = GetTrackWeight(static_cast<int>(trackIndex));
	}
	for (size_t trackIndex = 0; trackIndex < mTracks.size(); ++trackIndex)
	{
		mTracks[trackIndex].fadeStartWeight = weights[trackIndex];
	}

	// ほぼ重みの無いクリップは見た目に影響しないため、切り替え時に破棄して評価の負荷を抑える。
	// 重みの合計は1なので、少なくとも1つは破棄されずに残る。
	std::erase_if(mTracks, [](const Track& track) { return track.fadeStartWeight <= MathUtility::ZeroEpsilon; });
	// 新しいクリップの枠を空けるため、上限に達していれば重みの最も小さいクリップから破棄する。
	while (mTracks.size() >= MaxTracks)
	{
		const auto smallest = std::min_element(mTracks.begin(), mTracks.end(),
			[](const Track& left, const Track& right) { return left.fadeStartWeight < right.fadeStartWeight; });
		mTracks.erase(smallest);
	}

	// 破棄した分だけ合計が1を下回るため、残ったクリップの重みの比を保ったまま合計を1へ戻す。
	float totalWeight = 0.0f;
	for (const Track& track : mTracks)
	{
		totalWeight += track.fadeStartWeight;
	}
	for (Track& track : mTracks)
	{
		track.fadeStartWeight /= totalWeight;
	}

	Track track;
	track.clip = std::move(clip);
	track.speed = (std::max)(speed, 0.0f);
	track.isPlaying = isPlaying;
	track.loop = loop;
	mTracks.push_back(std::move(track));
	mFadeDuration = duration;
	mFadeElapsed = 0.0f;
}

void AnimationBlender::SetSpeed(float speed)
{
	if (mTracks.empty())
	{
		return;
	}
	mTracks.back().speed = (std::max)(speed, 0.0f);
}

void AnimationBlender::Update(float deltaTime, float playbackSpeed, bool isPlaying, bool loop)
{
	mFiredEvents.clear();
	if (mTracks.empty())
	{
		return;
	}

	Track& current = mTracks.back();
	current.isPlaying = isPlaying;
	current.loop = loop;
	if (loop) current.hasReachedEnd = false;

	// 補間は再生速度や一時停止に関係なく実時間で進める。
	// 足運びを外部から指定するために停止している間も、クリップの切り替えは完了させる必要がある。
	// イベントにはこのフレームの重みを添えるため、時刻を進める前に補間を進めておく。
	if (mTracks.size() > 1)
	{
		mFadeElapsed += deltaTime;
	}

	// 歩きから走りへの補間中に両方の足音が鳴るなど、同じ役割のイベントが重ならないよう、
	// 通常のイベントは最も重いクリップからだけ発火させる。重みが等しい場合は、後から再生した新しいクリップを優先する。
	size_t dominantIndex = 0;
	float dominantWeight = -1.0f;
	for (size_t trackIndex = 0; trackIndex < mTracks.size(); ++trackIndex)
	{
		const float weight = GetTrackWeight(static_cast<int>(trackIndex));
		if (weight >= dominantWeight)
		{
			dominantWeight = weight;
			dominantIndex = trackIndex;
		}
	}

	const float playbackDelta = deltaTime * playbackSpeed;
	for (size_t trackIndex = 0; trackIndex < mTracks.size(); ++trackIndex)
	{
		Track& track = mTracks[trackIndex];
		if (track.isPlaying)
		{
			AdvanceTrack(track, playbackDelta * track.speed, GetTrackWeight(static_cast<int>(trackIndex)), trackIndex == dominantIndex);
		}
	}

	if (mTracks.size() > 1 && mFadeElapsed >= mFadeDuration)
	{
		mTracks.erase(mTracks.begin(), mTracks.end() - 1);
		mFadeDuration = 0.0f;
		mFadeElapsed = 0.0f;
	}
}

/**
 * @brief 再生の緩急に使うカーブを取得する
 * @details
 * - クリップとイベント設定があるかを確認する
 * - キーが設定されていれば、そのカーブを返す
 * @return 使用するカーブ。等速で再生する場合は nullptr
 */
const TimeCurve* AnimationBlender::Track::GetCurve() const
{
	if (!clip || !clip->events)
	{
		return nullptr;
	}

	const std::optional<TimeCurve>& timeCurve = clip->events->GetTimeCurve();
	// キーが空なら等速再生なので、カーブなしと同じ扱いにする。
	if (!timeCurve.has_value() || timeCurve->GetKeys().empty())
	{
		return nullptr;
	}

	return &timeCurve.value();
}

/**
 * @brief カーブ適用前の再生秒数を、元のモーション内の秒数へ変換する
 * @details
 * - カーブがなければ、再生秒数をそのまま使う
 * - クリップの長さで割って再生の割合を求め、カーブからモーション内の位置の割合を読み取る
 * - 位置の割合を秒数に戻して、イベントの判定や姿勢の計算に渡す
 * @param playbackTime 速度倍率を反映した、カーブ適用前の再生秒数
 * @return 元のモーション内の秒数。カーブがありクリップの長さが正でなければ 0 秒
 */
float AnimationBlender::Track::ToClipTime(float playbackTime) const
{
	const TimeCurve* timeCurve = GetCurve();
	if (!timeCurve)
	{
		return playbackTime;
	}

	const float clipDurationSeconds = static_cast<float>(clip->GetDurationSeconds());
	const bool hasPositiveDuration = clipDurationSeconds > 0.0f;
	if (!hasPositiveDuration)
	{
		return 0.0f;
	}

	const float playbackProgress = playbackTime / clipDurationSeconds;

	const float clipProgress = timeCurve->Evaluate(playbackProgress);
	const float clipTime = clipProgress * clipDurationSeconds;
	return clipTime;
}

/**
 * @brief 描画する姿勢を計算するためのクリップ内の秒数を返す
 * @details
 * - カーブがなければ、そのまま再生秒数を使う
 * - 再生位置を直接指定した直後は指定された秒数を使い、通常再生中はカーブで変換する
 * @return 姿勢を計算するときに参照するクリップ内の秒数
 */
float AnimationBlender::Track::GetPoseTime() const
{
	if (!GetCurve())
	{
		return time;
	}

	if (soughtClipTime.has_value())
	{
		// タイムラインで選んだ姿勢をそのまま表示できるよう、再生時刻から再計算せずに指定値を使う。
		return soughtClipTime.value();
	}

	return ToClipTime(time);
}

/**
 * @brief 指定したクリップ内の位置に移動する
 * @details
 * - 先頭を 0、終端を 1 として、指定された位置をクリップ内の秒数に直す
 * - カーブがあれば逆引きして再生を再開する時刻を求める
 * - 飛ばした区間をイベントの判定対象から外す
 * @param phase クリップ内の位置の割合
 */
void AnimationBlender::SetNormalizedTime(float phase)
{
	if (mTracks.empty() || !mTracks.back().clip)
	{
		return;
	}

	Track& current = mTracks.back();
	const float clipDurationSeconds = static_cast<float>(current.clip->GetDurationSeconds());
	const float clipProgress = std::clamp(phase, 0.0f, 1.0f);
	const float requestedClipTime = clipProgress * clipDurationSeconds;

	current.soughtClipTime.reset();
	if (const TimeCurve* timeCurve = current.GetCurve())
	{
		const float playbackProgress = timeCurve->InverseEvaluate(clipProgress);
		current.time = playbackProgress * clipDurationSeconds;
		current.soughtClipTime = requestedClipTime;
	}
	else
	{
		current.time = requestedClipTime;
	}
	// 外部から飛ばした先は通過したものとみなさず、そこから再生で進めた分だけをイベントの対象にする。
	// 先頭を指定した場合も、時刻0のイベントを改めて鳴らさない。
	current.hasAdvanced = true;
	current.hasReachedEnd = false;
}

float AnimationBlender::GetTime() const
{
	return mTracks.empty() ? 0.0f : mTracks.back().GetPoseTime();
}

float AnimationBlender::GetPlaybackTime() const
{
	return mTracks.empty() ? 0.0f : mTracks.back().time;
}

const AnimationClip* AnimationBlender::GetClip() const
{
	return mTracks.empty() ? nullptr : mTracks.back().clip.get();
}

const AnimationClip* AnimationBlender::GetTrackClip(int trackIndex) const
{
	if (trackIndex < 0 || static_cast<size_t>(trackIndex) >= mTracks.size())
	{
		return nullptr;
	}
	return mTracks[trackIndex].clip.get();
}

bool AnimationBlender::HasTrackReachedEnd(int trackIndex) const
{
	return trackIndex >= 0 && static_cast<size_t>(trackIndex) < mTracks.size() && mTracks[trackIndex].hasReachedEnd;
}

float AnimationBlender::GetTrackTime(int trackIndex) const
{
	if (trackIndex < 0 || static_cast<size_t>(trackIndex) >= mTracks.size())
	{
		return 0.0f;
	}
	return mTracks[trackIndex].GetPoseTime();
}

float AnimationBlender::GetTrackSpeed(int trackIndex) const
{
	if (trackIndex < 0 || static_cast<size_t>(trackIndex) >= mTracks.size())
	{
		return 0.0f;
	}
	return mTracks[trackIndex].speed;
}

/**
 * @brief 指定番号のクリップの現在の重みを求める
 * @param trackIndex クリップの番号
 * @return 重み（0～1）。範囲外では0
 *
 * 現在のクリップは進行度に応じて0から1へ増え、それ以外のクリップは補間開始時点の重みの比を保ったまま
 * 残りを分け合う。そのため補間中のどの時点でも重みの合計は1になる。
 */
float AnimationBlender::GetTrackWeight(int trackIndex) const
{
	if (trackIndex < 0 || static_cast<size_t>(trackIndex) >= mTracks.size())
	{
		return 0.0f;
	}
	if (mTracks.size() == 1)
	{
		return 1.0f;
	}

	const float progress = CalculateFadeProgress();
	if (static_cast<size_t>(trackIndex) == mTracks.size() - 1)
	{
		return progress;
	}
	return mTracks[trackIndex].fadeStartWeight * (1.0f - progress);
}

float AnimationBlender::CalculateFadeProgress() const
{
	if (mTracks.size() <= 1 || mFadeDuration <= 0.0f)
	{
		return 1.0f;
	}
	// 線形のままだと補間の開始と終了の瞬間に動きの速さが急に変わって関節がカクつくため、両端での変化の傾きを0にする。
	return MathUtility::SmoothStep(mFadeElapsed / mFadeDuration);
}

/**
 * @brief 再生時刻を進め、ループ設定に応じて終端で折り返すか止め、通過したイベントを集める
 * @details
 * - 前回の位置を元のモーション内の秒数に直して、イベントの通過範囲の始点に使う
 * - ループ再生は時刻を先頭へ折り返し、一回再生は終端の秒数で止める
 * - 今回進んだ範囲で通過したイベントを集める
 * @param track 進めるクリップ
 * @param deltaTime 再生速度を掛けた経過時間（秒）
 * @param weight このクリップの現在の重み。イベントの通知に含める
 * @param isDominant このクリップが最も重いか。falseならalwaysFireのイベントだけを集める
 *
 * ループ無効時はクリップ終端で停止し、終端を越えた評価を防止する。
 * イベントは「前回の時刻を含まず、今回の時刻を含む」区間で判定し、フレームの区切りと時刻がずれても鳴らし漏れや二重発火が無いようにする。
 */
void AnimationBlender::AdvanceTrack(Track& track, float deltaTime, float weight, bool isDominant)
{
	if (!track.clip)
	{
		return;
	}

	const float previousTime = track.time;
	const float previousClipTime = track.soughtClipTime ? *track.soughtClipTime : track.ToClipTime(previousTime);
	if (deltaTime > 0.0f) track.soughtClipTime.reset();
	const bool includeStart = !track.hasAdvanced;
	track.time += deltaTime;
	const float durationSeconds = static_cast<float>(track.clip->GetDurationSeconds());
	if (durationSeconds <= 0.0f)
	{
		return;
	}

	// 時刻が進んでいなければ何も通過していない。先頭のイベントは、実際に再生が進んだフレームで拾う。
	const bool hasMoved = deltaTime > 0.0f;
	if (hasMoved && (!track.GetCurve() || track.time >= durationSeconds || track.ToClipTime(track.time) > previousClipTime))
	{
		track.hasAdvanced = true;
	}

	if (track.loop)
	{
		if (track.clip->events && track.clip->events->GetHitboxRange() && !track.hasWarnedLoopRange)
		{
			// 区間はループの継ぎ目をまたげない。同じ再生中に毎フレーム警告を繰り返さない。
			std::cerr << "Hitbox ignored during looping playback: " << track.clip->events->GetFilePath() << '\n';
			track.hasWarnedLoopRange = true;
		}
		// 終端へ移動した直後は、再生時刻が進むまで最後の姿勢を表示できるようにする。
		if (!hasMoved)
		{
			return;
		}

		const float unwrappedTime = track.time;
		track.time = std::fmod(unwrappedTime, durationSeconds);
		if (deltaTime >= durationSeconds)
		{
			// 長い停止の後などで1フレームに1周以上進んだ場合は、同じイベントを何度も鳴らさないよう1周分だけ発火させる。
			CollectPassedEvents(track, 0.0f, durationSeconds, true, weight, isDominant);
		}
		else if (unwrappedTime >= durationSeconds)
		{
			// 終端を越えて先頭へ戻った場合は、前回から終端までと、先頭から今回までの2つの区間を順に調べる。
			// 先頭側は時刻0ちょうども含め、ループの継ぎ目に置いたイベントを取りこぼさない。
			CollectPassedEvents(track, previousClipTime, durationSeconds, includeStart, weight, isDominant);
			CollectPassedEvents(track, 0.0f, track.ToClipTime(track.time), true, weight, isDominant);
		}
		else
		{
			if (track.hasAdvanced) CollectPassedEvents(track, previousClipTime, track.ToClipTime(track.time), includeStart, weight, isDominant);
		}
	}
	else
	{
		// 終端まで再生した後や終端を直接指定した後は、その姿勢を保つ。終端のイベントは再通知しない。
		if (previousTime >= durationSeconds)
		{
			track.time = durationSeconds;
			return;
		}
		if (!hasMoved)
		{
			return;
		}

		// 加算の丸めで完了が1フレーム遅れないよう、終端付近まで進んだら正確な終了時刻を設定する。
		const float endThreshold = durationSeconds - MathUtility::ZeroEpsilon;
		if (track.time >= endThreshold)
		{
			track.time = durationSeconds;
			track.hasReachedEnd = true;
			track.hasAdvanced = true;
		}

		if (track.hasAdvanced)
		{
			const float endClipTime = track.ToClipTime(track.time);
			CollectPassedEvents(track, previousClipTime, endClipTime, includeStart, weight, isDominant);
		}
	}
}

void AnimationBlender::CollectPassedEvents(const Track& track, float startTime, float endTime, bool includeStart, float weight, bool isDominant)
{
	if (!track.clip || !track.clip->events)
	{
		return;
	}

	const size_t firstIndex = mFiredEvents.size();
	const auto& table = *track.clip->events;
	for (const size_t index : table.GetPointEventIndices())
	{
		const AnimationEvent& animationEvent = table.GetEvents()[index];
		if (!isDominant && !animationEvent.alwaysFire)
		{
			continue;
		}

		// 開始時刻ちょうどのイベントは前回のUpdateの区間の終端として発火済みなので、通常は含めない。
		const bool isAfterStart = includeStart ? animationEvent.time >= startTime : animationEvent.time > startTime;
		if (isAfterStart && animationEvent.time <= endTime)
		{
			mFiredEvents.push_back({ animationEvent, track.clip.get(), weight });
		}
	}

	// 一覧は時刻順とは限らないため、1フレームで複数のイベントを通過したときも受け取り側が時刻順に処理できるよう並べ直す。
	std::stable_sort(mFiredEvents.begin() + firstIndex, mFiredEvents.end(),
		[](const AnimationEventInfo& left, const AnimationEventInfo& right)
		{
			return left.animationEvent.time < right.animationEvent.time;
		});
}

/**
 * @brief 再生中の全クリップの姿勢を重みで混ぜ、ノードごとのローカル姿勢を求める
 * @param mesh 姿勢を求めるモデル
 * @param localPose ノード番号順のローカル姿勢の格納先
 *
 * 位置と拡大は重み付きの平均、回転は符号をそろえた重み付きの和を正規化して混ぜる（正規化線形補間）。
 * 球面線形補間を2つずつ重ねる方法と違い、3つ以上のクリップでも1回の正規化で済む。
 */
void AnimationBlender::EvaluateLocalPose(const SkeletalMesh& mesh, std::vector<SkeletalMesh::NodeTransform>& localPose) const
{
	if (mTracks.empty())
	{
		mesh.SampleLocalPose(nullptr, 0.0f, localPose);
		return;
	}

	// 重みを持つクリップだけを評価する。補間開始直後の新しいクリップは重みが0になる。
	std::array<size_t, MaxTracks> activeIndices{};
	std::array<float, MaxTracks> activeWeights{};
	size_t activeCount = 0;
	for (size_t trackIndex = 0; trackIndex < mTracks.size(); ++trackIndex)
	{
		const float weight = GetTrackWeight(static_cast<int>(trackIndex));
		if (weight > 0.0f)
		{
			activeIndices[activeCount] = trackIndex;
			activeWeights[activeCount] = weight;
			++activeCount;
		}
	}

	// 1つのクリップだけで姿勢が決まる場合は、混ぜる計算による誤差を出さないようそのまま評価する。
	if (activeCount <= 1)
	{
		const Track& track = activeCount == 1 ? mTracks[activeIndices[0]] : mTracks.back();
		// トラックの再生時刻は AdvanceTrack が折り返す。姿勢はクリップ内の位置から読み取る。
		const float poseTime = track.GetPoseTime();
		mesh.SampleLocalPose(track.clip.get(), poseTime, localPose, SkeletalMesh::PoseTimeMode::Clamp);
		return;
	}

	// 1つ目のクリップの姿勢に重みを掛け、そこへ2つ目以降を重み付きで足し込む。
	const Track& firstTrack = mTracks[activeIndices[0]];
	const float firstPoseTime = firstTrack.GetPoseTime();
	mesh.SampleLocalPose(firstTrack.clip.get(), firstPoseTime, localPose, SkeletalMesh::PoseTimeMode::Clamp);
	const float firstWeight = activeWeights[0];
	for (SkeletalMesh::NodeTransform& transform : localPose)
	{
		transform.scale *= firstWeight;
		transform.rotation *= firstWeight;
		transform.translation *= firstWeight;
	}

	for (size_t activeIndex = 1; activeIndex < activeCount; ++activeIndex)
	{
		const Track& track = mTracks[activeIndices[activeIndex]];
		const float weight = activeWeights[activeIndex];
		const float poseTime = track.GetPoseTime();
		mesh.SampleLocalPose(track.clip.get(), poseTime, mSamplePose, SkeletalMesh::PoseTimeMode::Clamp);

		const size_t nodeCount = (std::min)(localPose.size(), mSamplePose.size());
		for (size_t nodeIndex = 0; nodeIndex < nodeCount; ++nodeIndex)
		{
			SkeletalMesh::NodeTransform& blended = localPose[nodeIndex];
			const SkeletalMesh::NodeTransform& sample = mSamplePose[nodeIndex];
			blended.scale += sample.scale * weight;
			blended.translation += sample.translation * weight;

			// qと-qは同じ回転を表すが、符号が逆のまま足すと打ち消し合い、遠回りの回転になる。
			// 合成中の回転との内積が負なら符号を反転し、同じ側の表現にそろえてから足す。
			const Quaternion rotation = blended.rotation.Dot(sample.rotation) < 0.0f ? -sample.rotation : sample.rotation;
			blended.rotation += rotation * weight;

			// どれか1つのクリップでもキーを持つノードは、読み込んだ行列ではなく合成した成分を使う必要がある。
			blended.isBindPose = blended.isBindPose && sample.isBindPose;
		}
	}

	// 重み付きで足した回転は単位長でなくなるため、回転として使えるよう単位長へ戻す。
	for (SkeletalMesh::NodeTransform& transform : localPose)
	{
		if (transform.rotation.LengthSquared() > MathUtility::ZeroEpsilon)
		{
			transform.rotation.Normalize();
		}
		else
		{
			transform.rotation = Quaternion::Identity;
		}
	}
}
