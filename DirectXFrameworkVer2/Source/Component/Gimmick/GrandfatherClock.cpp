#include "GrandfatherClock.h"

#include "GameObject.h"
#include "Component/Item/ItemComponent.h"
#include "SoundEventSystem.h"
#include "Transform.h"

namespace
{
	constexpr const char* ClockMinuteHandItemId = "clock_minute_hand";
}

GrandfatherClock::GrandfatherClock(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("InstalledHandObject", "Installed Hand Object", mInstalledHandObject);
	RegisterBoolProperty("IsHandInstalled", "Is Hand Installed", mIsHandInstalled);
}

void GrandfatherClock::StartRuntime()
{
	SyncInstalledHandVisibility();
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
	SyncInstalledHandVisibility();

	// 演出音は敵の聴覚に通知せず、時計の位置から再生する。
	SoundEmitRequest chime{};
	chime.seLabel = SE_LABEL::CLOCK_CHIME;
	chime.source = mOwner;
	if (mTransform)
	{
		chime.position = mTransform->GetWorldPosition();
	}
	SoundEventSystem::GetInstance().Emit(chime);
	return ItemUseResult::Succeeded;
}

void GrandfatherClock::SyncInstalledHandVisibility()
{
	if (GameObject* hand = mInstalledHandObject.Get())
	{
		hand->SetActive(mIsHandInstalled);
	}
}
