#pragma once

class ShadowRenderer;

/**
 * @brief Shadow Passへ参加する描画Componentが実装するインターフェース
 */
class IShadowCaster
{
public:
	virtual ~IShadowCaster() = default;

	/**
	 * @brief Shadow Pass用のジオメトリを描画する
	 * @param shadowRenderer Shadow Passの状態とConstantBufferを管理するRenderer
	 */
	virtual void DrawShadow(ShadowRenderer& shadowRenderer) = 0;
};
