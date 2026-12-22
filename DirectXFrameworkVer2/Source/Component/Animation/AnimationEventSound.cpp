#include "AnimationEventSound.h"
#include "GameObject.h"
#include "SoundEventSystem.h"
#include "Transform.h"
#include <iostream>

void AnimationEventSound::StartRuntime()
{
	// クリップに PlaySE がなくても、重複した設定は Play 開始時に見つけられるようにする。
	if (mOwner->GetComponent<AnimationEventSound>() != this)
	{
		std::cerr << "Duplicate AnimationEventSound: " << mOwner->GetName() << '\n';
	}
}

/** @details
 * - 有効な先頭の音声コンポーネントだけが PlaySE の通知を受け付ける
 * - 効果音名を解決し、所有者の位置と発生源を指定して鳴らす
 */
void AnimationEventSound::OnAnimationEvent(const AnimationEventInfo& info)
{
	if (!IsEnabled() || info.animationEvent.name != PlaySEEventName) return;
	// 先頭が無効でも後続に肩代わりさせず、先頭を削除した場合は残ったコンポーネントで鳴らす。
	if (mOwner->GetComponent<AnimationEventSound>() != this) return;

	const std::optional<SELabel> label = FindSELabel(info.animationEvent.stringParameter);
	if (!label)
	{
		std::cerr << "Unknown SE in animation event: " << info.animationEvent.stringParameter << std::endl;
		return;
	}

	SoundEmitRequest request{};
	request.seLabel = label;
	request.position = mTransform ? mTransform->GetWorldPosition() : DirectX::SimpleMath::Vector3::Zero;
	// 発生源を自分にし、自分の聴覚が自分の動作音を物音として拾わないようにする。
	request.source = mOwner;
	SoundEventSystem::GetInstance().Emit(request);
}
