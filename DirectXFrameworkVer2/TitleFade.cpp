#include "TitleFade.h"
#include "GameObject.h"


void TitleFade::Start()
{
	mImage = mOwner->GetComponent<Image>();
}

void TitleFade::Update(float deltaTime)
{
	mProggresRate = std::clamp(mProggresRate + deltaTime / mFadeTime, 0.0f, 1.0f);
	DirectX::SimpleMath::Color color(0, 0, 0, mProggresRate);
	mImage->SetColor(color);

	//if(mProggresRate )
}

void TitleFade::Draw(Renderer* renderer)
{

}
