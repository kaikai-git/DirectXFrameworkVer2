#include "GrandfatherClock.h"

#include "GameObject.h"
#include "Component/Item/ItemComponent.h"
#include "SoundEventSystem.h"
#include "Transform.h"
#include <algorithm>
#include <cmath>

namespace
{
	constexpr const char* ClockMinuteHandItemId = "clock_minute_hand";
}

GrandfatherClock::GrandfatherClock(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("InstalledHandObject", "Installed Hand Object", mInstalledHandObject);
	RegisterBoolProperty("IsHandInstalled", "Is Hand Installed", mIsHandInstalled);
	RegisterFloatProperty("ChimeIntervalSeconds", "Chime Interval (s)", mChimeIntervalSeconds, 0.5f, 0.1f, 600.0f);
}

void GrandfatherClock::StartRuntime()
{
	mElapsedSinceChime = 0.0f;
	SyncInstalledHandVisibility();
}

void GrandfatherClock::UpdateRuntime(float deltaTime)
{
	if (!mIsHandInstalled)
	{
		return;
	}

	const float interval = (std::max)(mChimeIntervalSeconds, 0.1f);
	mElapsedSinceChime += deltaTime;
	if (mElapsedSinceChime < interval)
	{
		return;
	}

	// フレーム落ちしても同時に何度も鳴らさず、端数だけを次の周期へ持ち越す。
	mElapsedSinceChime = std::fmod(mElapsedSinceChime, interval);
	EmitChime();
}

void GrandfatherClock::StartEditor()
{
	SyncInstalledHandVisibility();
}

ItemUseResult GrandfatherClock::OnItemUsed(ItemComponent& item, const ItemUseContext&)
{
	if (mIsHandInstalled || item.GetItemId() != ClockMinuteHandItemId)
	{
		return ItemUseResult::Failed;
	}

	// 成功後の再使用を拒否し、消費されるアイテムの代わりに時計側の針を表示する。
	mIsHandInstalled = true;
	mElapsedSinceChime = 0.0f;
	SyncInstalledHandVisibility();

	// 取付直後にも鳴らし、以後の周期音と同じ設定で聴覚通知と再生を行う。
	EmitChime();
	return ItemUseResult::Succeeded;
}

void GrandfatherClock::EmitChime()
{
	SoundEmitRequest chime{};
	chime.seLabel = SE_LABEL::CLOCK_CHIME;
	chime.source = mOwner;
	if (mTransform)
	{
		chime.position = mTransform->GetWorldPosition();
	}
	SoundEventSystem::GetInstance().Emit(chime);
}

void GrandfatherClock::SyncInstalledHandVisibility()
{
	if (GameObject* hand = mInstalledHandObject.Get())
	{
		hand->SetActive(mIsHandInstalled);
	}
}
