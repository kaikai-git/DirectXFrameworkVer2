#include "TrajectoryRibbonRenderer.h"
#include "Physics/MathUtility.h"
#include "Renderer.h"
#include "Shader.h"
#include "VertexBuffer.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace
{
	// リボンの断面の頂点。外側を透明にして内側へ向けて濃くすることで、細いリボンでも縁がギザつかない。
	struct RibbonEdge
	{
		float offset;	//幅の半分を1とした中心からの位置
		float alpha;	//この位置の不透明度の倍率
	};
	constexpr std::array<RibbonEdge, 4> RibbonEdges = { { { -1.0f, 0.0f }, { -0.45f, 1.0f }, { 0.45f, 1.0f }, { 1.0f, 0.0f } } };

	// 手元でリボンの端が手に持ったアイテムのモデルへ急に現れて見えないよう、全長に対するこの割合で徐々に濃くする。
	constexpr float RibbonFadeInRange = 0.06f;
	// 着弾点が無い軌道では、全長に対するこの割合から先を徐々に消し、そこが着弾点だと誤解されないようにする。
	constexpr float RibbonFadeOutStart = 0.6f;

	// 光の半径を1とした同心円。中心へ向けて急激に明るくすることで、芯のある淡い光に見せる。
	// 芯は半径の1割ほどに小さく保ち、その外側の淡い部分を広く取って、着弾点の周りに大きく霞がかかって見えるようにする。
	struct GlowRing
	{
		float radius;	//光の半径を1とした位置
		float alpha;	//この位置の不透明度の倍率
	};
	constexpr std::array<GlowRing, 6> GlowRings = { { { 0.0f, 1.0f }, { 0.044f, 0.95f }, { 0.12f, 0.5f }, { 0.28f, 0.24f }, { 0.55f, 0.08f }, { 1.0f, 0.0f } } };
	constexpr int GlowSegmentCount = 24;

	/** @brief 予測線の描画で全てのインスタンスが共有するGPU資源 */
	struct TrajectoryRenderResources
	{
		Shader shader;
		VertexBuffer<Vertex2D> vertexBuffer;
		std::size_t vertexCapacity = 0;	//頂点バッファへ格納できる頂点数
		bool hasFailed = false;			//Shaderの作成に失敗したか
	};

	/**
	 * @brief 予測線の共有GPU資源を取得する
	 * @return 予測線を描くアイテムごとにShaderをコンパイルし直さないよう、全てのインスタンスで共有する資源
	 */
	TrajectoryRenderResources& GetTrajectoryRenderResources()
	{
		static TrajectoryRenderResources resources;
		return resources;
	}

	/**
	 * @brief 位置と色から頂点を作る
	 * @param position 頂点のワールド座標
	 * @param color 頂点の色
	 * @param alpha 頂点の不透明度
	 * @return UVを使わない頂点
	 */
	Vertex2D MakeVertex(const DirectX::SimpleMath::Vector3& position, const DirectX::SimpleMath::Color& color, float alpha)
	{
		Vertex2D vertex{};
		vertex.position = position;
		vertex.color = DirectX::SimpleMath::Color(color.R(), color.G(), color.B(), alpha);
		vertex.uv = DirectX::SimpleMath::Vector2::Zero;
		return vertex;
	}

	/**
	 * @brief 四角形を2枚の三角形として頂点列へ追加する
	 * @param a 四角形の角。bと隣り合う
	 * @param b 四角形の角。aとdに隣り合う
	 * @param c 四角形の角。aとdに隣り合う
	 * @param d 四角形の角。aの対角
	 * @param outVertices 頂点の追加先
	 */
	void AppendQuad(const Vertex2D& a, const Vertex2D& b, const Vertex2D& c, const Vertex2D& d, std::vector<Vertex2D>& outVertices)
	{
		outVertices.push_back(a);
		outVertices.push_back(b);
		outVertices.push_back(c);
		outVertices.push_back(b);
		outVertices.push_back(d);
		outVertices.push_back(c);
	}
}

void TrajectoryRibbonRenderer::Draw(
	Renderer* renderer,
	const std::vector<DirectX::SimpleMath::Vector3>& points,
	bool hasImpactPoint,
	const Style& style)
{
	if (!renderer || points.size() < 2)
	{
		return;
	}

	// ビュー行列の逆行列はカメラのワールド行列で、1～2行目がカメラの右・上方向を表す。
	const DirectX::SimpleMath::Matrix cameraWorld = renderer->GetViewMatrix().Invert();
	const DirectX::SimpleMath::Vector3 cameraPosition = cameraWorld.Translation();
	const DirectX::SimpleMath::Vector3 cameraRight(cameraWorld._11, cameraWorld._12, cameraWorld._13);
	const DirectX::SimpleMath::Vector3 cameraUp(cameraWorld._21, cameraWorld._22, cameraWorld._23);

	mVertices.clear();
	AppendRibbonVertices(points, cameraPosition, style.startWidth, style.endWidth, style.color, !hasImpactPoint, mVertices);

	if (hasImpactPoint)
	{
		// 遠い着弾点でも見失わないよう、光の大きさをカメラからの距離に比例させて画面上の大きさを保つ。
		const DirectX::SimpleMath::Vector3& impactPoint = points.back();
		const float markerSize = (cameraPosition - impactPoint).Length() * style.impactMarkerSize;
		AppendImpactGlowVertices(impactPoint, cameraRight, cameraUp, markerSize, style.color, mVertices);
	}

	DrawVertices(renderer);
}

void TrajectoryRibbonRenderer::DrawVertices(Renderer* renderer)
{
	if (mVertices.empty())
	{
		return;
	}

	TrajectoryRenderResources& resources = GetTrajectoryRenderResources();
	if (resources.hasFailed)
	{
		return;
	}

	if (!resources.shader.IsValid())
	{
		// 頂点色をそのまま出すShaderを使い、照明やテクスチャに左右されない色で描く。
		// 作成に失敗した場合に毎フレーム作り直してエラーを出し続けないよう、一度だけ試す。
		if (FAILED(resources.shader.Create("Shader/VertexShader.hlsl", "Shader/DebugLinePixelShader.hlsl", InputElementType::Sprite)))
		{
			resources.hasFailed = true;
			return;
		}
	}

	if (mVertices.size() > resources.vertexCapacity)
	{
		// 軌道の長さで頂点数が毎回変わるため、作り直しが続かないよう余裕を持って確保する。
		const std::vector<Vertex2D> initialVertices(mVertices.size() * 2);
		resources.vertexBuffer.Create(initialVertices);
		resources.vertexCapacity = initialVertices.size();
	}
	resources.vertexBuffer.Update(mVertices);

	// 頂点はすでにワールド座標なので、描画時のワールド行列には単位行列を使う。
	DirectX::SimpleMath::Matrix identity = DirectX::SimpleMath::Matrix::Identity;
	renderer->SetWorldMatrix(&identity);

	ID3D11DeviceContext* deviceContext = Renderer::GetDeviceContext();
	deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	resources.shader.SetGPU();
	resources.vertexBuffer.SetGPU();
	deviceContext->Draw(static_cast<UINT>(mVertices.size()), 0);
}

void TrajectoryRibbonRenderer::AppendRibbonVertices(
	const std::vector<DirectX::SimpleMath::Vector3>& points,
	const DirectX::SimpleMath::Vector3& cameraPosition,
	float startWidth,
	float endWidth,
	const DirectX::SimpleMath::Color& color,
	bool fadeOutTail,
	std::vector<Vertex2D>& outVertices)
{
	if (points.size() < 2)
	{
		return;
	}

	float totalLength = 0.0f;
	for (std::size_t pointIndex = 1; pointIndex < points.size(); ++pointIndex)
	{
		totalLength += (points[pointIndex] - points[pointIndex - 1]).Length();
	}
	if (totalLength <= MathUtility::ZeroEpsilon)
	{
		return;
	}

	std::array<Vertex2D, RibbonEdges.size()> previousSection{};
	bool hasPreviousSection = false;
	DirectX::SimpleMath::Vector3 previousSide = DirectX::SimpleMath::Vector3::Zero;
	float traveledLength = 0.0f;

	for (std::size_t pointIndex = 0; pointIndex < points.size(); ++pointIndex)
	{
		if (pointIndex > 0)
		{
			traveledLength += (points[pointIndex] - points[pointIndex - 1]).Length();
		}
		const float progress = traveledLength / totalLength;

		// 前後の点を結んだ向きを接線とし、点の所でリボンの向きが急に折れないようにする。
		DirectX::SimpleMath::Vector3 tangent =
			points[(std::min)(pointIndex + 1, points.size() - 1)] - points[pointIndex > 0 ? pointIndex - 1 : 0];
		DirectX::SimpleMath::Vector3 toCamera = cameraPosition - points[pointIndex];
		const float cameraDistance = toCamera.Length();
		tangent.Normalize();
		toCamera.Normalize();

		// 接線と視線の両方に垂直な向きへ広げることで、どの角度から見てもリボンの面をカメラへ向ける。
		DirectX::SimpleMath::Vector3 side = tangent.Cross(toCamera);
		// 接線と視線がほぼ平行だと外積の向きが定まらないため、外積の長さの二乗がほぼ0なら前の点の向きを使う。
		if (side.LengthSquared() > MathUtility::ZeroEpsilon)
		{
			side.Normalize();
			// 視線と接線の位置関係が入れ替わると外積の符号が反転してリボンがねじれるため、前の点の向きへそろえる。
			if (side.Dot(previousSide) < 0.0f)
			{
				side = -side;
			}
			previousSide = side;
		}
		else
		{
			// 投げる方向を真正面から見ている点では広げる向きが定まらないため、前の点の向きを使う。
			side = previousSide;
		}

		// 向きが定まる点が現れるまでは、断面を作れないためリボンを始めない。
		if (side.LengthSquared() <= MathUtility::ZeroEpsilon)
		{
			continue;
		}

		// 幅をカメラからの距離に比例させ、遠近法に左右されずに画面上で手前から着弾点へ細くなるようにする。
		const float widthRatio = startWidth + (endWidth - startWidth) * progress;
		const float halfWidth = cameraDistance * widthRatio * 0.5f;

		float opacity = color.A() * (std::min)(progress / RibbonFadeInRange, 1.0f);
		if (fadeOutTail)
		{
			opacity *= std::clamp((1.0f - progress) / (1.0f - RibbonFadeOutStart), 0.0f, 1.0f);
		}

		std::array<Vertex2D, RibbonEdges.size()> section{};
		for (std::size_t edgeIndex = 0; edgeIndex < RibbonEdges.size(); ++edgeIndex)
		{
			const RibbonEdge& edge = RibbonEdges[edgeIndex];
			section[edgeIndex] = MakeVertex(points[pointIndex] + side * (edge.offset * halfWidth), color, opacity * edge.alpha);
		}

		if (hasPreviousSection)
		{
			for (std::size_t edgeIndex = 0; edgeIndex + 1 < RibbonEdges.size(); ++edgeIndex)
			{
				AppendQuad(previousSection[edgeIndex], previousSection[edgeIndex + 1], section[edgeIndex], section[edgeIndex + 1], outVertices);
			}
		}
		previousSection = section;
		hasPreviousSection = true;
	}
}

void TrajectoryRibbonRenderer::AppendImpactGlowVertices(
	const DirectX::SimpleMath::Vector3& center,
	const DirectX::SimpleMath::Vector3& right,
	const DirectX::SimpleMath::Vector3& up,
	float size,
	const DirectX::SimpleMath::Color& color,
	std::vector<Vertex2D>& outVertices)
{
	if (size <= 0.0f)
	{
		return;
	}

	const float radius = size * 0.5f;
	for (int segmentIndex = 0; segmentIndex < GlowSegmentCount; ++segmentIndex)
	{
		const float startAngle = DirectX::XM_2PI * segmentIndex / GlowSegmentCount;
		const float endAngle = DirectX::XM_2PI * (segmentIndex + 1) / GlowSegmentCount;

		// カメラの右・上方向へ円を広げることで、画面上の位置によらず正円の光に見せる。
		const DirectX::SimpleMath::Vector3 startDirection = right * std::cos(startAngle) + up * std::sin(startAngle);
		const DirectX::SimpleMath::Vector3 endDirection = right * std::cos(endAngle) + up * std::sin(endAngle);

		for (std::size_t ringIndex = 0; ringIndex + 1 < GlowRings.size(); ++ringIndex)
		{
			const GlowRing& inner = GlowRings[ringIndex];
			const GlowRing& outer = GlowRings[ringIndex + 1];
			AppendQuad(
				MakeVertex(center + startDirection * (radius * inner.radius), color, color.A() * inner.alpha),
				MakeVertex(center + startDirection * (radius * outer.radius), color, color.A() * outer.alpha),
				MakeVertex(center + endDirection * (radius * inner.radius), color, color.A() * inner.alpha),
				MakeVertex(center + endDirection * (radius * outer.radius), color, color.A() * outer.alpha),
				outVertices);
		}
	}
}
