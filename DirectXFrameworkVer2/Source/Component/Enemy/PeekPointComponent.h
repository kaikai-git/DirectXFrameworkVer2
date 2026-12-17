#pragma once
#include "Component.h"
#include <vector>

/**
 * @brief Wardenが左手をついて覗き込める場所。家具の子の空のGameObjectに付けて置く
 *
 * 所有GameObjectのTransformの位置が左の掌を置く点、正面がWardenが立って向く方向になる。
 * 1つの家具に複数置けるので、辺や角ごとに違う場所・向きから覗かせられる。
 * どこに立つか・どのクリップを使うかはWardenのクリップと縮尺で決まるため、ここでは使う側に左右されない掌の点と見る位置だけを持つ。
 * 作られたときに一覧へ登録し、破棄されるときに外す。
 */
class PeekPointComponent : public Component
{
	DECLARE_COMPONENT(PeekPointComponent)

public:
	PeekPointComponent(GameObject* owner, int updateOrder = 100);
	~PeekPointComponent() override;

	/** @return シーンにあるすべての覗き場所。使えない物も含むので、使う前にIsUsableで調べる */
	static const std::vector<PeekPointComponent*>& GetInstances() { return sInstances; }

	/**
	 * @brief 今この覗き場所を使ってよいか調べる
	 * @return 使える場合はtrue
	 */
	bool IsUsable() const;

	/** @brief 左の掌を置く点（ワールド座標）を取得する */
	DirectX::SimpleMath::Vector3 GetPalmPosition() const;

	/**
	 * @brief 敵が立って向く方向を、水平な単位ベクトルで取得する
	 *
	 * 敵は床に立つため、覗き場所が傾いていても水平な向きだけを使う。
	 * @param facing 向きの格納先
	 * @return 覗き場所の正面が真上・真下を向いていて、水平な向きが定まらない場合はfalse
	 */
	bool TryGetFacingDirection(DirectX::SimpleMath::Vector3& facing) const;

	/**
	 * @brief 覗いて確認する位置（ワールド座標）を取得する
	 *
	 * LookOffsetを、覗き場所の水平な向きから見た右・上・前として掌の点に足す。家具の拡大率は掛けない。
	 * @param lookPosition 見る位置の格納先
	 * @return 水平な向きが定まらない場合はfalse
	 */
	bool TryGetLookPosition(DirectX::SimpleMath::Vector3& lookPosition) const;

	float GetTriggerRadius() const { return mTriggerRadius; }
	bool IsPeekEnabled() const { return mIsPeekEnabled; }
	void SetPeekEnabled(bool isEnabled) { mIsPeekEnabled = isEnabled; }

	/**
	 * @brief 掌の点・向き・見る位置・反応する範囲を描く
	 *
	 * どのビューに出すかは、デバッグ描画のAIカテゴリの設定に従う。
	 * 掌の点・向き・見る位置は橙、反応する範囲は紫で描く。
	 * 使えない覗き場所は灰色（反応する範囲はより暗い灰色）で描き、配置中に外れていることを見分けられるようにする。
	 * 立ち位置はWardenのクリップで決まるため、ここでは描かない。
	 * @param renderer 描画中ウィンドウのRenderer
	 */
	void DrawDebug(Renderer* renderer) override;
	DebugDrawCategory GetDebugDrawCategory() const override { return DebugDrawCategory::SmartObject; }

private:
	// シーンの破棄より後まで残るよう、関数内staticではなくクラスのstaticとして持つ。
	static std::vector<PeekPointComponent*> sInstances;

	DirectX::SimpleMath::Vector3 mLookOffset = DirectX::SimpleMath::Vector3(6.0f, -9.0f, 20.0f);	//覗いて確認する位置。掌の点から見た右・上・前の距離（ゲーム内の単位）。既定値はv39・v40が見ている先と同じ
	float mTriggerRadius = 15.0f;																	//捜索の行き先が見る位置からこの水平距離以内なら、ここで覗き込む
	bool mIsPeekEnabled = true;																		//覗き場所として使うか。falseの間は捜索AIが選ばない
};
