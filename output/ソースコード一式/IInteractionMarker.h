#pragma once

#include <SimpleMath.h>
#include <string>

/**
 * @brief 白い円のマーカーと、調べる操作のプロンプト（キー・矢印・名前）を出す対象が実装するインターフェース
 *
 * 表示するかの判定と描画は、プレイヤー側のItemPickupMarker（白い円）とItemPickupPrompt（プロンプト）が行う。
 * 対象の種類ごとにプロンプトを出せる条件や置き方が違うため、対象側は「今プロンプトを出してよいか」と
 * 「どこにどの大きさで出すか」だけを返す。
 */
class IInteractionMarker
{
public:
	virtual ~IInteractionMarker() = default;

	/**
	 * @brief 調べる操作を今受け付けられ、プロンプトを出してよい状態かを返す
	 *
	 * 白い円とプロンプトはどちらもこの判定に従う。実際に調べたときの処理と食い違わないように実装する。
	 * @return プロンプトを出してよい場合はtrue
	 */
	virtual bool IsInteractionPromptAvailable() const = 0;

	/**
	 * @brief 白い円のマーカーを出す設定かを返す
	 * @return 出す場合はtrue。falseでも、照準を合わせた時のプロンプトは出す
	 */
	virtual bool IsMarkerEnabled() const = 0;

	/**
	 * @brief マーカーの直径を返す
	 * @return ワールド単位の直径
	 */
	virtual float GetMarkerSize() const = 0;

	/**
	 * @brief 白い円とプロンプトを出すワールド座標を返す
	 * @return プロンプトの矢印が指す位置
	 */
	virtual DirectX::SimpleMath::Vector3 GetMarkerPosition() const = 0;

	/**
	 * @brief 視線の遮蔽や向きの判定でレイを向ける、対象の形状の中心を返す
	 * @return 形状の中心のワールド座標
	 */
	virtual DirectX::SimpleMath::Vector3 GetShapeCenter() const = 0;

	/**
	 * @brief プロンプトに添える名前を返す
	 * @return 表示する名前。空の場合は名前とバナーを出さず、キーと矢印だけを出す
	 */
	virtual std::string GetPromptName() const { return {}; }
};
