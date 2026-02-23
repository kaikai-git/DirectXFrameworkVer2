#include "SpriteRenderer.h"
#include "ResourseManager.h"
SpriteRenderer::SpriteRenderer(GameObject* owner, const int& updateOrder, const std::string filePath)
	: Component(owner, updateOrder)
{
	componentName = "SpriteRenderer";

	texture = ResourseManager::LoadTexture(filePath);
	
}

SpriteRenderer::~SpriteRenderer()
{
	srv.Reset(); // –¾Ž¦“I‚ÉSRV‚ð‰ð•ú
}

void SpriteRenderer::Draw(Renderer* renderer)
{
	texture->SetGPU();

}

