#pragma once
#include "Component.h"
#include "FootstepSurface.h"

/** @brief 物理用の床を分割せず、足音の材質を指定する箱。重なった場所では優先度の大きい箱を使う。 */
class FootstepSurfaceVolume : public Component
{
	DECLARE_COMPONENT(FootstepSurfaceVolume)
	FootstepSurface mSurface = FootstepSurface::Wood;
	DirectX::SimpleMath::Vector3 mSize{ 10, 10, 10 };
	int mPriority = 0;

public:
	/**
	 * @brief 編集画面から材質・範囲・優先度を保存できるようにする
	 * @param owner 床材の範囲を置くオブジェクト
	 */
	explicit FootstepSurfaceVolume(GameObject* owner);
	/**
	 * @brief ワールド座標を箱のローカル座標へ戻して内外を判定する
	 * @param point 足元のワールド座標
	 * @return 境界を含む箱の内側ならtrue
	 */
	bool Contains(const DirectX::SimpleMath::Vector3& point) const;
	/**
	 * @brief 接地した時点の材質を選ぶ。範囲外なら元の音を保つ
	 * @param point 発音位置
	 * @return 最優先の床材。優先度が同じならシーンの先頭側を優先
	 */
	static FootstepSurface At(const DirectX::SimpleMath::Vector3& point);
	/**
	 * @brief 材質を指定した範囲をサウンドのデバッグ表示に重ねる
	 * @param renderer 描画先。線の登録には共通のデバッグ描画を使う
	 */
	void DrawDebug(Renderer* renderer) override;
	/** @brief 他のデバッグ図形と独立して足音の範囲を切り替える */
	DebugDrawCategory GetDebugDrawCategory() const override { return DebugDrawCategory::Sound; }
};
