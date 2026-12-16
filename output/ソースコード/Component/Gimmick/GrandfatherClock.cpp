#include "GrandfatherClock.h"
#include "System/GameLoop/GameTime.h"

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

GrandfatherClock::GrandfatherClock(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterGameObjectProperty("InstalledHandObject", "取り付けた針オブジェクト", mInstalledHandObject);
	RegisterBoolProperty("IsHandInstalled", "針取り付け済みフラグ", mIsHandInstalled);
	RegisterIntProperty("CallClockNum", "鐘の回数", mCallClockNum, 1.0f, 1, 100);
	RegisterFloatProperty("ChimeIntervalSeconds", "鐘の間隔 (秒)", mChimeIntervalSeconds, 0.1f, 0.1f, 60.0f);
}

void GrandfatherClock::StartRuntime()
{
	// 保存時点で取り付け済みの時計は鳴り終えたものとして扱い、Play開始時に鳴らし直さない。
	mRemainingChimeCount = 0;
	mElapsedSinceChime = 0.0f;
	SyncInstalledHandVisibility();
}

void GrandfatherClock::UpdateRuntime()
{
	const float deltaTime = Time::GetDeltaTime();
	// 取り付け時の連続した演出音を鳴らし終えたら、それ以降は鳴らさない。
	if (mRemainingChimeCount <= 0)
	{
		return;
	}

	// Propertyの範囲外の値が入っても、fmodの0除算や毎フレームの連打にならないよう下限を設ける。
	const float interval = (std::max)(mChimeIntervalSeconds, 0.1f);
	mElapsedSinceChime += deltaTime;
	if (mElapsedSinceChime < interval)
	{
		return;
	}

	// フレーム落ちしても同時に何度も鳴らさず、端数だけを次の1回へ持ち越す。
	// 1フレームで減らす残り回数は1回だけなので、遅れても設定した回数は最後まで鳴らす。
	mElapsedSinceChime = std::fmod(mElapsedSinceChime, interval);
	EmitChime();
}

void GrandfatherClock::StartEditor()
{
	SyncInstalledHandVisibility();
}

ItemUseResult GrandfatherClock::OnItemUsed(ItemComponent& item, const ItemUseContext&)
{
	if (mIsHandInstalled || item.GetItemID() != ClockMinuteHandItemId)
	{
		return ItemUseResult::Failed;
	}

	// 成功後の再使用を拒否し、消費されるアイテムの代わりに時計側の針を表示する。
	mIsHandInstalled = true;
	SyncInstalledHandVisibility();

	// 取り付けた瞬間に1回目を鳴らし、残りはUpdateRuntimeで間隔をあけて鳴らす。
	// 間隔の計測は1回目を鳴らした時点から始める。
	mRemainingChimeCount = mCallClockNum;
	mElapsedSinceChime = 0.0f;
	EmitChime();
	return ItemUseResult::Succeeded;
}

void GrandfatherClock::EmitChime()
{
	// 鳴らした分だけ残り回数を減らし、UpdateRuntimeがCallClockNumを超えて鳴らさないようにする。
	--mRemainingChimeCount;

	SoundEmitRequest chime{};
	chime.seLabel = SELabel::ClockChime;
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
