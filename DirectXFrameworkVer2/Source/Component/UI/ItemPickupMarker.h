#pragma once

#include "Component.h"
#include <SimpleMath.h>
#include <memory>
#include <string>
#include <vector>

class PlayerDetector;
class Texture;

/**
 * @brief プレイヤーから見えている取得可能なアイテムの上に、白い円のマーカーを表示する
 *
 * PlayerDetectorと同じプレイヤーに配置する。表示する距離と画像はここで一括して決め、
 * マーカーの大きさや位置のずれはアイテムごとにItemComponentで設定する。
 * UIレイヤーのオブジェクトはWorld UI Passで描画されないため、UI用のオブジェクトには配置しない。
 */
class ItemPickupMarker : public Component
{
	DECLARE_COMPONENT(ItemPickupMarker)

public:
	/**
	 * @brief このフレームに描画するマーカー1つ分の情報
	 */
	struct Marker
	{
		DirectX::SimpleMath::Vector3 position;	//マーカーの中心のワールド座標
		float size = 0.0f;						//マーカーの直径（ワールド単位）
	};

	/**
	 * @brief 表示距離と画像をComponentのProperty一覧へ登録する
	 * @param owner 所有するGameObject。PlayerDetectorを持つプレイヤーを想定する
	 * @param updateOrder 更新順序。取得処理の後に判定するため、PlayerDetectorより大きくする
	 */
	ItemPickupMarker(GameObject* owner, const int& updateOrder = 100);

	/** @brief 前のセッションで判定したマーカーを消し、毎フレームの検索を避けるため同じプレイヤーのPlayerDetectorを保持する */
	void StartRuntime() override;
	/**
	 * @brief シーン内の取得可能なアイテムから、プレイヤーに見えているものを集める
	 * @param deltaTime シミュレーションの経過時間
	 */
	void UpdateRuntime(float deltaTime) override;
	/**
	 * @brief 集めたマーカーを、描画中ウィンドウのカメラへ向けて描画する
	 * @param renderer 描画中ウィンドウのRenderer
	 */
	void DrawWorldUI(Renderer* renderer) override;

	const std::vector<Marker>& GetVisibleMarkers() const { return mVisibleMarkers; }

private:
	// シーンの調査距離(15.2)の内側に収め、マーカーが出ているのに調べられない距離を作らない
	float mShowDistance = 15.0f;					//プレイヤーカメラからアイテムの形状の中心までの、表示する最大距離
	std::string mIconKey = "prompt_ring";			//マーカーに使うスプライトのキー
	std::shared_ptr<Texture> mIconTexture;			//読み込み済みのマーカー画像
	std::string mLoadedIconKey;						//mIconTextureの読み込み元のキー。設定変更の検出に使う
	std::vector<Marker> mVisibleMarkers;			//このフレームに描画するマーカー
	PlayerDetector* mDetector = nullptr;			//同じプレイヤーのPlayerDetector。所有者が同じため寿命も同じになる

	/**
	 * @brief マーカー画像のキーが変わった場合だけ画像を読み込み直す
	 */
	void LoadIconTexture();
};
