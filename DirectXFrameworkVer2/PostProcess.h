#pragma once
#include <d3d11.h>

class Renderer;
class PostProcess
{
	ID3D11Texture2D* mSceneTexture = nullptr;
	ID3D11RenderTargetView* mSceneRenderTargetView = nullptr;
	ID3D11ShaderResourceView* mSceneShaderResourceView = nullptr;

public:
	void Draw(Renderer* renderer);
};

