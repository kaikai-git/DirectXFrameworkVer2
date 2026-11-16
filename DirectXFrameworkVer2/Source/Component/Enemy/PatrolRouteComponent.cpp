#include "PatrolRouteComponent.h"
#include "PatrolPointComponent.h"
#include "GameObject.h"
#include "Transform.h"
#include "SceneManager.h"
#include "DebugDraw.h"
#include "Debugger.h"
#include <imgui.h>

using DirectX::SimpleMath::Matrix;
using DirectX::SimpleMath::Vector3;

namespace
{
	constexpr const char* PointsKey = "PatrolPoints";	//地点のUUID配列を保存するJSONキー

	const Vector3 RouteColor(0.2f, 0.9f, 0.4f);		//番号と順路の線の色
	const Vector3 TargetColor(1.0f, 0.5f, 0.0f);	//今目指している地点の色
	constexpr float LineHeightOffset = 0.3f;		//床の面と重なってちらつかないよう、順路の線を浮かせる高さ
	constexpr float NumberHeight = 6.0f;			//地点から番号の下端までの高さ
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
			// 文字列でない要素も空の参照として読み込まれ、巡回順の番号はずれない。空の参照は巡回時に飛ばされる。
			GameObjectReferenceList::Load(json, PointsKey, mPoints);
		},
		[this](nlohmann::json& json)
		{
			GameObjectReferenceList::Save(json, PointsKey, mPoints);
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
		DebugDraw::AddNumber(index + 1, position + Vector3::Up * NumberHeight, cameraRight, cameraUp, color);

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
