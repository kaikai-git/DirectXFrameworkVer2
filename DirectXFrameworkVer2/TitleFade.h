#pragma once
#include "Component.h"
#include <UI/Image.h>

class TitleFade :public Component
{
public :
	TitleFade(GameObject* owner, const int& updateOrder = 100) :Component(owner, updateOrder) {}
	~TitleFade() = default;
	void Start()override;

	void Update(float deltaTime) override;
	void Draw(Renderer* renderer) override;
	// フェード時間を設定する
	void SetFadeTime(float fadeTime) { mFadeTime = fadeTime; }
private:
	Image* mImage = nullptr;	// フェード用の画像
	float mFadeTime = 1.5f;		// フェードにかかる時間（秒）
	float mProggresRate = 0.0f;	// フェードの進行率（0.0～1.0）
};

