#pragma once
#include "VertexTypes.h"
#include <SimpleMath.h>
#include <vector>

class Renderer;

/**
 * @brief 投擲の予測線を、カメラの方を向いたリボンと着弾点の光として描画する
 *
 * 暗い場所でも見失わないよう、照明やテクスチャを使わず頂点色だけで描く。
 * リボンの幅と光の大きさはカメラからの距離に比例させ、遠近によらず画面上の太さを保つ。
 * 頂点はカメラの向きに合わせたワールド座標で作るため、描画のたびに軌道の点列から作り直す。
 */
class TrajectoryRibbonRenderer
{
public:
	/** @brief 予測線の見た目の設定 */
	struct Style
	{
		DirectX::SimpleMath::Color color = DirectX::SimpleMath::Color(1.0f, 1.0f, 1.0f, 1.0f); //リボンと光の色。alphaを不透明度として使う
		float startWidth = 0.0f; //始点側のリボンの幅。カメラからの距離に対する比率
		float endWidth = 0.0f; //終点側のリボンの幅。カメラからの距離に対する比率
		float impactMarkerSize = 0.0f; //着弾点の光の直径。カメラからの距離に対する比率
	};

	/**
	 * @brief 軌道の点列から予測線を描画する
	 * @param renderer 描画中ウィンドウのRenderer。保持しているビュー行列からリボンと光の向きを決める
	 * @param points 手元から終点までの軌道の点列
	 * @param hasImpactPoint 最後の点が着弾点の場合はtrue。trueなら着弾点に光を描き、falseならリボンの終端を徐々に消す
	 * @param style 見た目の設定
	 */
	void Draw(
		Renderer* renderer,
		const std::vector<DirectX::SimpleMath::Vector3>& points,
		bool hasImpactPoint,
		const Style& style);

	/**
	 * @brief 軌道の点列から、カメラの方を向いたリボンの三角形リストを作る
	 * @param points 手元から着弾点までの軌道の点列
	 * @param cameraPosition カメラのワールド座標
	 * @param startWidth 始点の幅。カメラからの距離に対する比率
	 * @param endWidth 終点の幅。カメラからの距離に対する比率
	 * @param color リボンの色。alphaを不透明度として使う
	 * @param fadeOutTail 終点へ向けて消していく場合はtrue。着弾点が無い軌道で使う
	 * @param outVertices 頂点の追加先
	 */
	static void AppendRibbonVertices(
		const std::vector<DirectX::SimpleMath::Vector3>& points,
		const DirectX::SimpleMath::Vector3& cameraPosition,
		float startWidth,
		float endWidth,
		const DirectX::SimpleMath::Color& color,
		bool fadeOutTail,
		std::vector<Vertex2D>& outVertices);
	/**
	 * @brief 中心から外周へ滑らかに消える、画面と平行な光の三角形リストを作る
	 * @param center 光の中心のワールド座標
	 * @param right カメラの右方向
	 * @param up カメラの上方向
	 * @param size 光の直径（ワールド単位）
	 * @param color 光の色。alphaを中心の不透明度として使う
	 * @param outVertices 頂点の追加先
	 */
	static void AppendImpactGlowVertices(
		const DirectX::SimpleMath::Vector3& center,
		const DirectX::SimpleMath::Vector3& right,
		const DirectX::SimpleMath::Vector3& up,
		float size,
		const DirectX::SimpleMath::Color& color,
		std::vector<Vertex2D>& outVertices);

private:
	std::vector<Vertex2D> mVertices; //予測線と着弾点の光の頂点。毎フレームの確保を避けるため保持する

	/**
	 * @brief 作成済みの予測線と光の頂点をGPUへ送って描画する
	 * @param renderer 描画中ウィンドウのRenderer
	 */
	void DrawVertices(Renderer* renderer);
};
