#include "VentCoverBehaviour.h"

#include "Component/Item/ItemComponent.h"
#include "Component/Player/PlayerInventory.h"
#include "GameObject.h"
#include "SoundManager.h"
#include <algorithm>

namespace
{
	constexpr float MinRemoveDuration = 0.1f;	//0秒での除算を避けるための、調べる秒数の下限
}

VentCoverBehaviour::VentCoverBehaviour(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	// プロジェクトに/utf-8指定が無く、通常の文字列リテラルはCP932になるため、UTF-8として明示する。
	mPromptName = reinterpret_cast<const char*>(u8"通気口のカバー");

	RegisterFloatProperty("RemoveDuration", "Remove Duration", mRemoveDuration, 0.1f, MinRemoveDuration, 120.0f);
	RegisterStringProperty("RequiredItemId", "Required Item Id", mRequiredItemId);
	RegisterStringProperty("PromptName", "Prompt Name", mPromptName);

	// 進行はPlayごとに最初からやり直すため、確認専用としシーンには保存しない。
	constexpr PropertyFlags RuntimeFlags = PropertyFlags::Debug | PropertyFlags::ReadOnly;
	RegisterFloatProperty("ElapsedTime", "Elapsed Time", mElapsedTime, 0.01f, 0.0f, 0.0f, RuntimeFlags);
	RegisterBoolProperty("IsRemoved", "Removed", mIsRemoved, RuntimeFlags);
}

VentCoverBehaviour::~VentCoverBehaviour()
{
	SetRemoveSoundPlaying(false);
}

void VentCoverBehaviour::StartRuntime()
{
	if (mOwner->GetLayer() != Layer::Interactable)
	{
		// GUIから組み立てた場合も、調査用レイの対象レイヤーへ自動的に登録する。
		mOwner->SetLayer(Layer::Interactable);
	}

	mElapsedTime = 0.0f;
	mIsRemoved = false;
	mIsHoldRequested = false;
	SetRemoveSoundPlaying(false);
}

void VentCoverBehaviour::UpdateRuntime(float deltaTime)
{
	// OnInteractingは調査レイが当たっている間しか呼ばれず、視線を外すと終了通知も届かない。
	// 記録を毎回消費することで、終了通知の有無によらず調べていないフレームには進行しない。
	const bool isHoldRequested = mIsHoldRequested;
	mIsHoldRequested = false;
	// 進行が進むフレームだけ作業音を鳴らす。視線を外した場合は終了通知が届かないため、
	// 記録の有無で毎フレーム判定し、調べるのをやめた時点で止める。
	SetRemoveSoundPlaying(isHoldRequested && !mIsRemoved);
	if (!isHoldRequested || mIsRemoved)
	{
		return;
	}

	const float duration = (std::max)(mRemoveDuration, MinRemoveDuration);
	mElapsedTime = (std::min)(mElapsedTime + deltaTime, duration);
	// 加算の丸めで指定時間にわずかに届かず外れ残ることがないよう、上限で止めた値と比べる。
	if (mElapsedTime >= duration)
	{
		mIsRemoved = true;
		// 非アクティブにすると以降の更新が呼ばれず作業音を止められないため、先に止めてから外れた音へ切り替える。
		SetRemoveSoundPlaying(false);
		SoundManager::GetInstance().PlaySE(SELabel::ItemDrop);
		// 非アクティブなGameObjectは描画・移動の当たり判定・調査レイのすべてから外れるため、これだけでダクトを通れるようになる。
		// 外れた後にこのComponentが行う処理は無いので、自身の更新が止まっても問題ない。
		mOwner->SetActive(false);
	}
}

void VentCoverBehaviour::OnInteractStart(GameObject*)
{
	// 進行はOnInteractingだけで扱うため、押し始めに固有の処理は無い
}

void VentCoverBehaviour::OnInteracting(GameObject* interactor)
{
	// 経過時間はここへ届かないため、進行はUpdateRuntimeで進める。
	if (CanHoldProgress(interactor))
	{
		mIsHoldRequested = true;
	}
}

void VentCoverBehaviour::OnInteractEnd(GameObject*)
{
	mIsHoldRequested = false;
	// 手を離した直後に無効化・非アクティブ化されると更新で止められないため、終了通知の時点でも止める。
	SetRemoveSoundPlaying(false);
}

void VentCoverBehaviour::SetRemoveSoundPlaying(bool shouldPlay)
{
	if (shouldPlay == mIsRemoveSoundPlaying)
	{
		return;
	}

	// ループするSEなので、毎フレームPlaySEを呼ぶとVoiceが重なり、停止後も音が残ってしまう。
	// 状態が切り替わった時だけ再生・停止し、発生元を指定して他の通気口の音を止めないようにする。
	mIsRemoveSoundPlaying = shouldPlay;
	SoundManager& sound = SoundManager::GetInstance();
	if (shouldPlay)
	{
		sound.PlaySE(SELabel::VentCover, 1.0f, mOwner);
	}
	else
	{
		sound.StopSE(SELabel::VentCover, mOwner);
	}
}

bool VentCoverBehaviour::CanHoldProgress(const GameObject* interactor) const
{
	// 調査レイは無効なComponentにも通知を送るため、無効化したカバーは外せず案内も出さないようここで止める。
	return mIsEnabled && !mIsRemoved && IsHoldingRequiredItem(interactor);
}

float VentCoverBehaviour::GetRemainingRatio() const
{
	if (mIsRemoved)
	{
		return 0.0f;
	}
	return 1.0f - std::clamp(mElapsedTime / (std::max)(mRemoveDuration, MinRemoveDuration), 0.0f, 1.0f);
}

bool VentCoverBehaviour::IsHoldingRequiredItem(const GameObject* interactor) const
{
	if (mRequiredItemId.empty())
	{
		return true;
	}
	const PlayerInventory* inventory = interactor ? interactor->GetComponent<PlayerInventory>() : nullptr;
	const ItemComponent* item = inventory ? inventory->GetSelectedItem() : nullptr;
	// 所持しているだけでは足りず、選択して手に持っている必要がある。
	return item && item->IsHeld() && item->GetItemID() == mRequiredItemId;
}
