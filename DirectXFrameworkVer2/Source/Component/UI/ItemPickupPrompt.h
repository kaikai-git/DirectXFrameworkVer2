#pragma once

#include "Component.h"
#include "GameObject/GameObjectReference.h"
#include "InputSystem.h"
#include <SimpleMath.h>
#include <string>

class Image;
class UIText;
class PlayerDetector;
class IInteractionMarker;
class Renderer;

/**
 * @brief 調べる操作の対象の位置へ、現在の操作デバイスに対応するキーと矢印、対象の名前を表示する
 *
 * 対象はIInteractionMarkerを実装したもの（アイテム、スイッチ）。名前の無い対象ではキーと矢印だけを出す。
 *
 * 表示はスクリーン空間のUIで行い、描画のたびにアイテムの位置を画面へ投影して案内全体を移動する。
 * 距離によって文字が小さくならず、どの距離でも読みやすい大きさのまま、アイテムを指して表示できる。
 */
class ItemPickupPrompt : public Component
{
	DECLARE_COMPONENT(ItemPickupPrompt)

public:

	ItemPickupPrompt(GameObject* owner, const int& updateOrder = 100);
	/** @brief Edit用の配置確認表示を、Play開始時には対象未検出として隠す */
	void StartRuntime() override;
	void UpdateRuntime(float deltaTime) override;
	/**
	 * @brief 取得対象のアイテムの位置を描画中ウィンドウのカメラで画面へ投影し、案内全体をそこへ移動する
	 *
	 * 親のDrawUIは子より先に呼ばれるため、ここで決めた位置で子の部品が描画される。
	 * Edit中は配置確認の表示を崩さないよう、位置も表示状態も変えない。
	 * @param renderer 描画中ウィンドウのRenderer
	 */
	void DrawUI(Renderer* renderer) override;

	/**
	 * @brief ワールド座標を、親の矩形の中心を原点とするUIのAnchoredPosition（ピクセル、下向きが正）へ変換する
	 * @param worldPosition 変換するワールド座標
	 * @param view カメラのビュー行列
	 * @param projection カメラのプロジェクション行列
	 * @param screenWidth 描画先の幅（ピクセル）
	 * @param screenHeight 描画先の高さ（ピクセル）
	 * @param parentCenter 親の矩形の中心の画面座標（ピクセル、左上原点）
	 * @param outPosition 変換したAnchoredPositionの出力先
	 * @return カメラの前方にあり変換できた場合はtrue。カメラの真横や背後の場合はfalse
	 */
	static bool TryProjectToAnchoredPosition(
		const DirectX::SimpleMath::Vector3& worldPosition,
		const DirectX::SimpleMath::Matrix& view,
		const DirectX::SimpleMath::Matrix& projection,
		float screenWidth,
		float screenHeight,
		const DirectX::SimpleMath::Vector2& parentCenter,
		DirectX::SimpleMath::Vector2& outPosition);

private:
	GameObjectReference mDetectorObject;
	GameObjectReference mKeyIconObject;
	GameObjectReference mNameTextObject;
	GameObjectReference mBackgroundObject;
	GameObjectReference mMarkerObject;
	std::string mKeyboardIconKey = "prompt_key_f";
	std::string mGamepadIconKey = "prompt_pad_a";
	PlayerDetector* mPlayerDetector = nullptr;
	Image* mKeyIcon = nullptr;
	UIText* mNameText = nullptr;
	Image* mBackground = nullptr;
	Image* mMarker = nullptr;
	DeviceType mAppliedDevice = DeviceType::GamePad;
	std::string mAppliedIconKey;
	bool mHasAppliedIcon = false;
	// 案内を出す対象のマーカー位置。対象はDrawUIまでに破棄され得るため、ポインタではなく座標だけを保持する
	DirectX::SimpleMath::Vector3 mAnchorWorldPosition = DirectX::SimpleMath::Vector3::Zero;
	bool mHasAnchor = false;	//このフレームに案内を出す対象があるか
	bool mShowName = false;		//名前と帯も出すか。スイッチなど名前の無い対象ではキーと矢印だけを出す

	/** @brief 破棄済みの部品を使わないよう、現在のシーンから参照を取り直す */
	void ResolveReferences();
	/**
	 * @brief 調べる操作と同じ対象から、今案内を出してよいアイテムやスイッチだけを選ぶ
	 * @return 案内を出す対象。対象が無ければnullptr
	 */
	const IInteractionMarker* FindFocusedTarget() const;
	/**
	 * @brief 制御用オブジェクトの更新を続けたまま、描画部品だけを表示・非表示にする
	 *
	 * 名前と帯は、表示する場合でも対象に名前がある時（mShowName）だけ出す。
	 * @param visible 表示する場合true
	 */
	void SetVisible(bool visible);
	/** @brief デバイス・画像設定・表示先が変わった場合だけ画像を差し替える */
	void ApplyKeyIcon();
};
