#include "PeekAction.h"
#include "Enemy/EnemyMover.h"
#include "Enemy/PeekPointComponent.h"
#include <algorithm>
#include <vector>

bool PeekAction::SetDestination(const DirectX::SimpleMath::Vector3& destination)
{
	End();
	if (!mContext || !mContext->enemyMover)
	{
		return false;
	}

	// 行き先が家具の陰にあり、覗き込んで確かめられる覗き場所があれば、行き先へ回り込む代わりにその立ち位置へ向かう。
	PeekPointComponent* point = nullptr;
	EnemyPeekPlanner::PeekPlan plan;
	if (mContext->peekPlanner &&
		mContext->peekPlanner->TryFindPeekForDestination(destination, point, plan) &&
		mContext->enemyMover->SetDestination(plan.standPosition))
	{
		mPhase = Phase::Approach;
		mPoint = point;
		mPlan = plan;
		return true;
	}
	return mContext->enemyMover->SetDestination(destination);
}

bool PeekAction::TryBeginAtStand()
{
	if (mPhase != Phase::Approach)
	{
		return false;
	}
	mPhase = Phase::Turn;
	mContext->enemyMover->LookAtDirection(mPlan.facing);
	return true;
}

bool PeekAction::Update(float deltaTime)
{
	// 家具が壊れたなどで覗き場所が使えなくなったら、手をつく先が無いので覗き込みをやめる。
	if (!IsPointUsable())
	{
		End();
		return false;
	}

	if (mPhase == Phase::Turn)
	{
		// 向き終えるまではクリップを始めない。
		if (mContext->enemyMover->IsTurning())
		{
			return true;
		}
		// 再生し終える時刻はクリップの長さで決める。EnemyAnimatorはクリップを等速で1回だけ再生するため、時間がずれない。
		mPhase = Phase::Play;
		mRemainingTime = mContext->peekPlanner->GetPeekDuration(mPlan);
		mContext->peekPlanner->BeginPeek(mPlan);
		return true;
	}

	mRemainingTime -= deltaTime;
	if (mRemainingTime > 0.0f)
	{
		return true;
	}
	End();
	return false;
}

void PeekAction::End()
{
	mPhase = Phase::None;
	mPoint = nullptr;
	mRemainingTime = 0.0f;
	if (mContext && mContext->peekPlanner)
	{
		mContext->peekPlanner->EndPeek();
	}
}

bool PeekAction::IsPointUsable() const
{
	if (!mPoint)
	{
		return false;
	}
	// 覗き場所は家具ごと破棄されることがあるため、一覧に残っているかを確かめてから触る。
	const std::vector<PeekPointComponent*>& instances = PeekPointComponent::GetInstances();
	if (std::find(instances.begin(), instances.end(), mPoint) == instances.end())
	{
		return false;
	}
	return mPoint->IsUsable();
}
