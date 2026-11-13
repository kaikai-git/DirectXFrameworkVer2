#pragma once

#include "Component.h"
#include <SimpleMath.h>
#include <memory>
#include <string>
#include <vector>
#include "Component/Player/PlayerDetector.h"

class Texture;

/**
 * @brief プレイヤーから見えている、取得できるアイテムや押せるスイッチの上に、白い円のマーカーを表示する
 *
 * 対象はIInteractionMarkerを実装したComponentを持つもの（ItemComponent、LightSwitch）。
 * 表示するのは、一定距離内にあり、カメラの正面から一定角度内で、壁に遮られていない対象だけ。
 * そのうち調べる操作で今すぐ調べられる対象は、同じ位置にItemPickupPromptが案内を出すため、白い円を描かない。
 * PlayerDetectorと同じプレイヤーに配置する。表示する距離・角度と画像はここで一括して決め、
 * マーカーの大きさや位置のずれは対象ごとに（ItemComponentやLightSwitchで）設定する。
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
		bool isPickupTarget = false;			//今すぐ調べられる対象か。trueなら取得案内が表示を引き継ぐため、白い円は描かない
	};

	/**
	 * @brief 表示距離と画像をComponentのProperty一覧へ登録する
	 * @param owner 所有するGameObject。PlayerDetectorを持つプレイヤーを想定する
	 * @param updateOrder 更新順序。取得処理の後に判定するため、PlayerDetectorより大きくする
	 */
	ItemPickupMarker(GameObject* owner, const int& updateOrder = 100);

	/** @brief Play開始時に、前のセッションで判定したマーカーを残さない */
	void StartRuntime() override;
	/**
	 * @brief シーン内のアイテムやスイッチから、表示距離・表示角度内にあり遮られていないものを集める
	 *
	 * PlayerDetectorが調べる対象に選んでいるものは、距離・角度に関係なく取得案内へ引き継ぐ対象として記録する。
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
	PlayerDetector* mDetector = nullptr;	
	float mShowDistance = 15.0f;					//プレイヤーカメラからアイテムの形状の中心までの、表示する最大距離
	float mShowAngle = 30.0f;						//カメラの正面からアイテムの形状の中心までの、表示する最大角度（度）
	std::string mIconKey = "prompt_ring";			//マーカーに使うスプライトのキー
	std::shared_ptr<Texture> mIconTexture;			//読み込み済みのマーカー画像
	std::string mLoadedIconKey;						//mIconTextureの読み込み元のキー。設定変更の検出に使う
	std::vector<Marker> mVisibleMarkers;			//このフレームに描画するマーカー

	/**
	 * @brief マーカー画像のキーが変わった場合だけ画像を読み込み直す
	 */
	void LoadIconTexture();
};
