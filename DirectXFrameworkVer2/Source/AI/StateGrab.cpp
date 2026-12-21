#include "StateGrab.h"
#include "EnemyAIContext.h"
#include "EnemyAIBlackBoard.h"
#include "Enemy/EnemyMover.h"
#include "GameObject.h"
#include "Player/PlayerCapture.h"
#include "Transform.h"

StateGrab::StateGrab(EnemyAIContext* context) : mContext(context) {}

/**
 * @details
 * - 敵の移動を止め、接触したプレイヤーの方へ向き直る
 * - プレイヤーに掴みを通知
 */
void StateGrab::EnterState()
{
	GameObject* player = mContext->enemyAIBlackBoard->mPlayer;
	if (!player) return;

	PlayerCapture* capture = player->GetComponent<PlayerCapture>();
	if (!capture || !capture->IsEnabled() || capture->IsCaptured()) return;

	EnemyMover* mover = mContext->enemyMover;
	GameObject* enemy = mover->GetOwner();
	mover->Stop();

	// 敵を即座にプレイヤーの方向へ向ける
	mover->FaceDirectionImmediately(player->GetTransform()->GetWorldPosition() - enemy->GetTransform()->GetWorldPosition());
	capture->OnCaptured(*enemy);
}
