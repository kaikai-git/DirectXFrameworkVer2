#pragma once

#include "AnimationEvent.h"

/**
 * @brief アニメーションイベントを受け取るComponentに実装するインターフェース
 *
 * 同じGameObjectのSkeletalMeshRendererが、再生中に通過したイベントを時刻順に通知する。
 * Unityのように関数名の文字列で呼び出す仕組みが無いため、イベント名を見て処理を選ぶ。
 * 通知はSkeletalMeshRendererのUpdateRuntime中に行われるため、Play中にだけ届く。
 */
class IAnimationEventReceiver
{
public:
	virtual ~IAnimationEventReceiver() = default;

	/**
	 * @brief 再生がイベントの時刻を通過したときに呼ばれる
	 * @param info 発火したイベントと、発火したクリップ・重み
	 */
	virtual void OnAnimationEvent(const AnimationEventInfo& info) = 0;
};
