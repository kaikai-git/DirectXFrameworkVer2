#include "PatrolRouteComponent.h"
#include "PatrolPointComponent.h"
#include "GameObject.h"
#include "Transform.h"
#include "SceneManager.h"
#include "DebugDraw.h"
#include "Debugger.h"
#include <imgui.h>
#include <string>
#include <utility>

using DirectX::SimpleMath::Matrix;
using DirectX::SimpleMath::Vector3;

namespace
{
	constexpr const char* PointsKey = "PatrolPoints";	//地点のUUID配列を保存するJSONキー

	const Vector3 RouteColor(0.2f, 0.9f, 0.4f);		//番号と順路の線の色
	const Vector3 TargetColor(1.0f, 0.5f, 0.0f);	//今目指している地点の色
	constexpr float LineHeightOffset = 0.3f;		//床の面と重なってちらつかないよう、順路の線を浮かせる高さ
	constexpr float NumberHeight = 6.0f;			//地点から番号の下端までの高さ
	constexpr float DigitHeight = 3.0f;				//番号の数字1つの高さ
	constexpr float DigitWidth = 1.5f;				//番号の数字1つの幅
	constexpr float DigitSpacing = 0.6f;			//数字と数字の間隔
	constexpr float TargetMarkerRadius = 2.5f;		//今目指している地点を囲む円の半径

	/**
	 * @brief 指定したGameObjectが巡回地点として選べるか調べる
	 * @param object 調べるGameObject
	 * @return PatrolPointComponentを持っている場合はtrue
	 */
	bool IsPatrolPointObject(const GameObject* object)
	{
		return object && object->GetComponent<PatrolPointComponent>() != nullptr;
	}

	/**
	 * @brief 7セグメント表示の要領で、1桁の数字を線で描く
	 *
	 * ワールド空間へ文字を描く仕組みが無いため、既存の線のデバッグ描画だけで番号を表す。
	 * @param digit 描く数字（0～9）
	 * @param origin 数字の左下のワールド座標
	 * @param right 数字の横方向の単位ベクトル
	 * @param up 数字の縦方向の単位ベクトル
	 * @param color 線の色
	 */
	void AddDigit(int digit, const Vector3& origin, const Vector3& right, const Vector3& up, const Vector3& color)
	{
		// セグメントの並びは 上・右上・右下・下・左下・左上・中央。数字ごとに点灯するものを1にする。
		constexpr bool Segments[10][7] =
		{
			{ 1, 1, 1, 1, 1, 1, 0 },	//0
			{ 0, 1, 1, 0, 0, 0, 0 },	//1
			{ 1, 1, 0, 1, 1, 0, 1 },	//2
			{ 1, 1, 1, 1, 0, 0, 1 },	//3
			{ 0, 1, 1, 0, 0, 1, 1 },	//4
			{ 1, 0, 1, 1, 0, 1, 1 },	//5
			{ 1, 0, 1, 1, 1, 1, 1 },	//6
			{ 1, 1, 1, 0, 0, 0, 0 },	//7
			{ 1, 1, 1, 1, 1, 1, 1 },	//8
			{ 1, 1, 1, 1, 0, 1, 1 },	//9
		};

		// 数字の枠の角と、左右の辺の中点。各セグメントはこの6点のうち2点を結ぶ線になる。
		const Vector3 bottomLeft = origin;
		const Vector3 bottomRight = origin + right * DigitWidth;
		const Vector3 middleLeft = origin + up * (DigitHeight * 0.5f);
		const Vector3 middleRight = middleLeft + right * DigitWidth;
		const Vector3 topLeft = origin + up * DigitHeight;
		const Vector3 topRight = topLeft + right * DigitWidth;

		const std::pair<Vector3, Vector3> segmentLines[7] =
		{
			{ topLeft, topRight },
			{ topRight, middleRight },
			{ middleRight, bottomRight },
			{ bottomLeft, bottomRight },
			{ middleLeft, bottomLeft },
			{ topLeft, middleLeft },
			{ middleLeft, middleRight },
		};

		for (int segment = 0; segment < 7; ++segment)
		{
			if (Segments[digit][segment])
			{
				DebugDraw::AddLine({ segmentLines[segment].first, segmentLines[segment].second, color });
			}
		}
	}

	/**
	 * @brief 指定した位置を中心に、カメラの方を向いた番号を線で描く
	 * @param number 描く番号（1以上）
	 * @param center 番号の下端中央のワールド座標
	 * @param right カメラの右方向
	 * @param up カメラの上方向
	 * @param color 線の色
	 */
	void AddNumber(std::size_t number, const Vector3& center, const Vector3& right, const Vector3& up, const Vector3& color)
	{
		const std::string digits = std::to_string(number);
		// 桁数が変わっても番号全体が地点の真上に来るよう、全体の幅の半分だけ左から描き始める。
		const float totalWidth = static_cast<float>(digits.size()) * DigitWidth + static_cast<float>(digits.size() - 1) * DigitSpacing;
		Vector3 origin = center - right * (totalWidth * 0.5f);
		for (const char digit : digits)
		{
			AddDigit(digit - '0', origin, right, up, color);
			origin += right * (DigitWidth + DigitSpacing);
		}
	}
}

PatrolRouteComponent::PatrolRouteComponent(GameObject* owner, int updateOrder)
	: Component(owner, updateOrder)
{
	RegisterCustomProperty(
		PropertyFlags::Default,
		[this]
		{
			DrawPointList();
		},
		[this](const nlohmann::json& json)
		{
			// キーが無い古いデータでは、現在の設定をそのまま残す。
			if (!json.contains(PointsKey) || !json[PointsKey].is_array())
			{
				return;
			}

			mPoints.clear();
			for (const auto& uuidJson : json[PointsKey])
			{
				GameObjectReference reference;
				// 参照先は使用時にUUIDで探すため、読み込み順に関係なくUUIDだけを先に保持してよい。
				// 文字列でない要素も空の参照として残し、巡回順の番号がずれないようにする。巡回時には飛ばされる。
				reference.SetUUID(uuidJson.is_string() ? uuidJson.get<std::string>() : std::string{});
				mPoints.push_back(reference);
			}
		},
		[this](nlohmann::json& json)
		{
			nlohmann::json uuids = nlohmann::json::array();
			for (const GameObjectReference& reference : mPoints)
			{
				uuids.push_back(reference.GetUUID());
			}
			json[PointsKey] = uuids;
		});
}

void PatrolRouteComponent::StartRuntime()
{
	// Playを始めるたびに最初の地点から回らせる。中断からの再開に使う番号は、同じPlayの間だけ引き継ぐ。
	mCurrentIndex = 0;
}

PatrolPointComponent* PatrolRouteComponent::GetPoint(std::size_t index) const
{
	if (index >= mPoints.size())
	{
		return nullptr;
	}

	// 地点が削除されているとUUIDから見つからず、nullptrになる。
	GameObject* pointObject = mPoints[index].Get();
	if (!pointObject)
	{
		return nullptr;
	}

	PatrolPointComponent* point = pointObject->GetComponent<PatrolPointComponent>();
	return point && point->IsUsable() ? point : nullptr;
}

std::size_t PatrolRouteComponent::GetCurrentIndex() const
{
	// Play中にInspectorで地点を減らすと番号が範囲を超えるため、剰余で範囲内へ収める。
	return mPoints.empty() ? 0 : mCurrentIndex % mPoints.size();
}

void PatrolRouteComponent::Advance()
{
	if (mPoints.empty())
	{
		mCurrentIndex = 0;
		return;
	}

	// 最後の地点の次は最初へ戻し、同じ順路を繰り返す。
	mCurrentIndex = (GetCurrentIndex() + 1) % mPoints.size();
}

void PatrolRouteComponent::AddPoint(GameObject* pointObject)
{
	GameObjectReference reference;
	reference.Set(pointObject);
	mPoints.push_back(reference);
}

void PatrolRouteComponent::DrawPointList()
{
	ImGui::TextUnformatted("Patrol Points (visited in this order)");

	for (std::size_t index = 0; index < mPoints.size(); ++index)
	{
		// 同じ見た目の選択欄とボタンが並ぶため、要素ごとにIDを分ける。
		ImGui::PushID(static_cast<int>(index));

		ImGui::Text("%2d", static_cast<int>(index) + 1);
		ImGui::SameLine();
		ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.5f);
		// 巡回地点にできないGameObjectを誤って選ばないよう、PatrolPointComponentを持つものだけを候補にする。
		mPoints[index].DebugGUI("##Point", IsPatrolPointObject);

		ImGui::SameLine();
		ImGui::BeginDisabled(index == 0);
		const bool moveUpRequested = ImGui::ArrowButton("##Up", ImGuiDir_Up);
		ImGui::EndDisabled();
		ImGui::SameLine();
		ImGui::BeginDisabled(index + 1 >= mPoints.size());
		const bool moveDownRequested = ImGui::ArrowButton("##Down", ImGuiDir_Down);
		ImGui::EndDisabled();
		ImGui::SameLine();
		const bool removeRequested = ImGui::Button("Remove");

		// 巡回で飛ばされる地点は、理由を横に出して設定の誤りに気付けるようにする。
		if (!GetPoint(index))
		{
			const GameObject* pointObject = mPoints[index].Get();
			const char* reason = "disabled";
			if (mPoints[index].GetUUID().empty())
			{
				reason = "not set";
			}
			else if (!pointObject)
			{
				reason = "missing";
			}
			else if (!IsPatrolPointObject(pointObject))
			{
				reason = "no PatrolPointComponent";
			}
			ImGui::SameLine();
			ImGui::TextDisabled("(skipped: %s)", reason);
		}

		ImGui::PopID();

		// 並べ替えや削除で要素の位置が変わるため、このフレームの表示はここで打ち切る。
		if (moveUpRequested)
		{
			std::swap(mPoints[index], mPoints[index - 1]);
			break;
		}
		if (moveDownRequested)
		{
			std::swap(mPoints[index], mPoints[index + 1]);
			break;
		}
		if (removeRequested)
		{
			mPoints.erase(mPoints.begin() + static_cast<std::ptrdiff_t>(index));
			break;
		}
	}

	if (ImGui::Button("Add Point"))
	{
		mPoints.emplace_back();
	}

	// 中断からどの地点へ復帰するかを確かめられるよう、Play中は目指している番号を出す。
	if (!mPoints.empty() && mOwner->IsRuntimeStarted())
	{
		ImGui::Text("Current Target: %d", static_cast<int>(GetCurrentIndex()) + 1);
	}
}

void PatrolRouteComponent::DrawDebug(Renderer* renderer)
{
	if (!renderer || !Debugger::GetInstance().mIsDebug)
	{
		return;
	}

	// 巡回経路は配置のための目印なので、プレイヤーが見るGameViewには出さない。
	if (DebugDrawSettings::IsDrawingView(DebugView::Game))
	{
		return;
	}

	// ビュー行列の逆行列はカメラのワールド行列なので、その右方向と上方向に沿って番号を描くと、
	// どの角度から見ても番号がカメラの方を向いて読める。
	const Matrix cameraWorld = renderer->GetViewMatrix().Invert();
	const Vector3 cameraRight = cameraWorld.Right();
	const Vector3 cameraUp = cameraWorld.Up();

	// 今目指している地点を区別するのはPlay中だけにする。Edit中は番号が常に最初を指していて、意味を持たないため。
	const bool isPatrolling = mOwner->IsRuntimeStarted() && SceneManager::GetInstance().IsRuntimeSession();
	const std::size_t currentIndex = GetCurrentIndex();

	// 順路の線は、巡回で実際に立ち寄る地点だけを結ぶ。飛ばされる地点は番号も線も描かない。
	bool hasFirstPosition = false;
	bool hasPreviousPosition = false;
	Vector3 firstPosition;
	Vector3 previousPosition;
	std::size_t usablePointCount = 0;

	for (std::size_t index = 0; index < mPoints.size(); ++index)
	{
		const PatrolPointComponent* point = GetPoint(index);
		if (!point)
		{
			continue;
		}

		const Vector3 position = point->GetPosition();
		const bool isCurrentTarget = isPatrolling && index == currentIndex;
		const Vector3 color = isCurrentTarget ? TargetColor : RouteColor;

		// 同じ地点を経路に2回入れている場合は番号が重なるが、線のつながりから順番を読み取れる。
		AddNumber(index + 1, position + Vector3::Up * NumberHeight, cameraRight, cameraUp, color);

		if (isCurrentTarget)
		{
			DebugDraw::AddCircle(position, TargetMarkerRadius, TargetColor, 24, LineHeightOffset);
			// 敵から目指している地点へ線を引き、複数の敵が居ても誰がどこへ向かっているかを分かるようにする。
			if (mTransform)
			{
				DebugDraw::AddLine({ mTransform->GetWorldPosition() + Vector3::Up * LineHeightOffset,
					position + Vector3::Up * LineHeightOffset, TargetColor });
			}
		}

		const Vector3 linePosition = position + Vector3::Up * LineHeightOffset;
		if (hasPreviousPosition)
		{
			DebugDraw::AddLine({ previousPosition, linePosition, RouteColor });
		}
		if (!hasFirstPosition)
		{
			firstPosition = linePosition;
			hasFirstPosition = true;
		}
		previousPosition = linePosition;
		hasPreviousPosition = true;
		++usablePointCount;
	}

	// 最後の地点から最初の地点へ戻る線。2地点では行きの線と同じ線になるため、3地点以上のときだけ描く。
	if (usablePointCount >= 3)
	{
		DebugDraw::AddLine({ previousPosition, firstPosition, RouteColor });
	}
}
