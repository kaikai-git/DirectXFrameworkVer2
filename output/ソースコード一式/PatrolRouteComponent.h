#pragma once
#include "Component.h"
#include "GameObject/GameObjectReference.h"
#include <cstddef>
#include <vector>

class PatrolPointComponent;

/**
 * @brief 敵が巡回する地点の順番を持つ。敵のGameObjectに付ける
 *
 * 登録した順に地点を回り、最後まで行くと最初へ戻る。地点はUUIDで参照するため、シーンを保存・再読み込みしても順番ごと維持される。
 * 今どの地点を目指しているかもここで持つ。巡回ステートが追跡や調査で中断されても番号が残り、復帰したときに同じ地点から再開できる。
 */
class PatrolRouteComponent : public Component
{
	DECLARE_COMPONENT(PatrolRouteComponent)

private:
	std::vector<GameObjectReference> mPoints;	//巡回する順に並べた地点への参照
	std::size_t mCurrentIndex = 0;				//今目指している地点の番号。保存せず、Play開始時に最初へ戻す

	/** @brief 地点の追加・削除・並べ替えを行うInspectorの一覧を表示する */
	void DrawPointList();

public:
	PatrolRouteComponent(GameObject* owner, int updateOrder = 30);
	void StartRuntime() override;

	std::size_t GetPointCount() const { return mPoints.size(); }

	/**
	 * @brief 指定した順番の地点を取得する
	 * @param index 巡回順の番号（0始まり）
	 * @return 巡回に使える地点。範囲外、参照先が削除済み、PatrolPointComponentが無い、無効化されている場合はnullptr
	 */
	PatrolPointComponent* GetPoint(std::size_t index) const;

	/**
	 * @brief 今目指している地点の番号を取得する
	 * @return 巡回順の番号（0始まり）。地点が1つも無い場合は0
	 */
	std::size_t GetCurrentIndex() const;

	/** @brief 今目指している地点を取得する @return 巡回に使える地点。使えない場合はnullptr */
	PatrolPointComponent* GetCurrentPoint() const { return GetPoint(GetCurrentIndex()); }

	/** @brief 目指す地点を次の順番へ進める。最後の地点の次は最初へ戻る */
	void Advance();

	/**
	 * @brief 経路の末尾へ地点を追加する
	 * @param pointObject PatrolPointComponentを持つGameObject
	 */
	void AddPoint(GameObject* pointObject);

	/**
	 * @brief 地点の番号、巡回順の線、今目指している地点の目印を描く
	 *
	 * どのビューに出すかは、デバッグ描画のAIカテゴリの設定に従う。
	 * @param renderer 描画中ウィンドウのRenderer。番号をカメラへ向けるためにビュー行列を使う
	 */
	void DrawDebug(Renderer* renderer) override;
	DebugDrawCategory GetDebugDrawCategory() const override { return DebugDrawCategory::AI; }
};
