#include "GameManager.h"
#include "SoundManager.h"
GameManager::GameManager(GameObject* owner, const int& updateOrder)
	: Component(owner, updateOrder)
{
	RegisterFloatProperty("BGMFadeInDuration", "BGM Fade In Duration", mBGMFadeInDuration, 0.1f, 0.0f, 30.0f);
}

void GameManager::StartRuntime()
{
	// 起床演出の暗転から目覚める流れに合わせ、環境音を無音から徐々に立ち上げる。
	// リトライ時もシーンの読み直しで呼ばれ、読み込み画面でフェードアウトした後に頭から流し直す。
	SoundManager::GetInstance().SwitchBGM(BGMLabel::Game, mBGMFadeInDuration);
}
