#pragma once
#include "Component.h"
#include "Texture.h"
#include <memory>
class SpriteRenderer :
    public Component
{
private:
	ComPtr<ID3D11ShaderResourceView>srv{};	//シェーダーリソースビュー
	std::shared_ptr<Texture> texture;
public:
	SpriteRenderer(GameObject* owner, const int& updateOrder = 100, const std::string filePath = "");

	~SpriteRenderer();
	void Draw(Renderer* renderer)override;
};

