#include "AnimationBlender.h"
#include "AnimationEventEditor.h"
#include "imgui.h"
#include "Asset/AssetRegistry.h"
#include "Renderer.h"
#include "ResourceManager.h"
#include "SkeletalMesh.h"
#include "TestSupport.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <nlohmann/json.hpp>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

using namespace DirectX::SimpleMath;

namespace
{
	/**
	 * @brief 2つの行列が誤差の範囲で一致するか調べる
	 *
	 * スケルトンの単位（cmかmか）で移動成分の大きさが変わっても同じ基準で比べられるよう、
	 * 期待値の大きさに比例した許容誤差を使う。
	 * @param actual 計算結果
	 * @param expected 期待値
	 * @return すべての要素が許容誤差以内ならtrue
	 */
	bool NearlyEqual(const Matrix& actual, const Matrix& expected)
	{
		constexpr float RelativeTolerance = 1.0e-4f;
		for (int row = 0; row < 4; ++row)
		{
			for (int column = 0; column < 4; ++column)
			{
				const float scale = (std::max)(1.0f, std::fabs(expected.m[row][column]));
				if (std::fabs(actual.m[row][column] - expected.m[row][column]) > RelativeTolerance * scale)
				{
					return false;
				}
			}
		}
		return true;
	}

	/**
	 * @brief nodeがancestor自身か、その子孫かを親をたどって調べる
	 * @param mesh 階層を持つモデル
	 * @param ancestor 祖先の候補
	 * @param node 調べるノード
	 * @return ancestorの部分木に含まれる場合はtrue
	 */
	bool IsInSubtree(const SkeletalMesh& mesh, int ancestor, int node)
	{
		for (int current = node; current >= 0; current = mesh.GetParentNodeIndex(current))
		{
			if (current == ancestor)
			{
				return true;
			}
		}
		return false;
	}

	/**
	 * @brief 毎フレーム用に分けた処理が、まとめて行う処理と同じ頂点を作ることを確かめる
	 *
	 * 作業用の配列を時刻をまたいで使い回し、前の時刻の値が残らないことも合わせて確かめる。
	 * @param mesh 検証するモデル
	 * @param clip 再生するクリップ
	 */
	void TestSplitPipelineMatchesBuild(const SkeletalMesh& mesh, const AnimationClip& clip)
	{
		std::vector<Matrix> nodeMatrices;
		std::vector<Matrix> boneMatrices;
		std::vector<Vertex3D> actual;
		std::vector<Vertex3D> expected;
		for (const float time : { 0.0f, 0.37f, 1.234f, 12.3f })
		{
			mesh.BuildSkinnedVertices(&clip, time, expected);
			mesh.EvaluatePose(&clip, time, nodeMatrices);
			mesh.BuildBoneMatrices(nodeMatrices, boneMatrices);
			mesh.SkinVertices(boneMatrices, actual);
			Require(!expected.empty() && actual.size() == expected.size(), "Split pipeline must produce every vertex");
			for (size_t index = 0; index < expected.size(); ++index)
			{
				Require(actual[index].position == expected[index].position && actual[index].normal == expected[index].normal,
					"Split pipeline must match BuildSkinnedVertices at time " + std::to_string(time) + ", vertex " + std::to_string(index));
			}
		}
	}

	/**
	 * @brief クリップ無しで求めたポーズが、読み込み時に保持したバインドポーズと一致することを確かめる
	 * @param mesh 検証するモデル
	 */
	void TestBindPose(const SkeletalMesh& mesh)
	{
		std::vector<Matrix> pose;
		mesh.EvaluatePose(nullptr, 3.0f, pose);
		Require(static_cast<int>(pose.size()) == mesh.GetNodeCount() && mesh.GetNodeCount() > 0, "Pose must cover every node");
		for (int node = 0; node < mesh.GetNodeCount(); ++node)
		{
			Require(pose[node] == mesh.GetBindNodeMatrix(node), "Pose without a clip must be the bind pose, node " + std::to_string(node));
		}
		Require(mesh.GetParentNodeIndex(0) == -1, "Root node must have no parent");
		Require(mesh.GetParentNodeIndex(-1) == -1 && mesh.GetParentNodeIndex(mesh.GetNodeCount()) == -1, "Out-of-range parent lookup must fail safely");
		Require(mesh.GetBindNodeMatrix(-1) == Matrix::Identity, "Out-of-range bind lookup must return identity");
	}

	/**
	 * @brief キーの間を補間し、範囲外では端のキーを使い、クリップの長さで先頭へ折り返すことを確かめる
	 *
	 * 頭だけにキーを持つクリップを作るため、頭の親はバインドポーズのままになり、期待値を独立に組み立てられる。
	 * @param mesh 検証するモデル
	 */
	void TestKeyInterpolation(const SkeletalMesh& mesh)
	{
		const int head = mesh.FindNodeIndex("head");
		Require(head >= 0, "Warden must have a head node");
		const Matrix parentBind = mesh.GetBindNodeMatrix(mesh.GetParentNodeIndex(head));

		const Vector3 startPosition(0.0f, 1.0f, 0.0f);
		const Vector3 endPosition(0.0f, 3.0f, 2.0f);
		const Quaternion endRotation = Quaternion::CreateFromAxisAngle(Vector3::UnitY, DirectX::XM_PIDIV2);

		AnimationClip clip;
		clip.ticksPerSecond = 10.0;
		clip.durationTicks = 20.0;
		AnimationClip::Channel& channel = clip.channels["head"];
		channel.positions = { { 0.0, startPosition }, { 10.0, endPosition } };
		channel.rotations = { { 0.0, Quaternion::Identity }, { 10.0, endRotation } };
		channel.scales = { { 0.0, Vector3::One } };

		const auto expectHead = [&](float timeSeconds, const Vector3& position, const Quaternion& rotation, const char* label)
			{
				std::vector<Matrix> pose;
				mesh.EvaluatePose(&clip, timeSeconds, pose);
				const Matrix expected = Matrix::CreateFromQuaternion(rotation) * Matrix::CreateTranslation(position) * parentBind;
				Require(NearlyEqual(pose[head], expected), std::string("Head pose must match ") + label);
			};

		// 1秒＝10tickなので0.5秒は2つのキーのちょうど中間。位置は平均、回転は0°と90°の中間の45°になる。
		const Quaternion halfRotation = Quaternion::CreateFromAxisAngle(Vector3::UnitY, DirectX::XM_PIDIV4);
		expectHead(0.0f, startPosition, Quaternion::Identity, "the first key");
		expectHead(0.5f, (startPosition + endPosition) * 0.5f, halfRotation, "the midpoint between keys");
		// 最後のキー（10tick）より後では、最後のキーの値を保つ。
		expectHead(1.5f, endPosition, endRotation, "the last key after it ends");
		// 2.5秒＝25tickは長さ20tickで折り返して5tickになり、中間と同じポーズになる。
		expectHead(2.5f, (startPosition + endPosition) * 0.5f, halfRotation, "the wrapped time");

		Require(std::fabs(clip.GetDurationSeconds() - 2.0) < 1.0e-9, "Duration must convert ticks to seconds");
	}

	/**
	 * @brief 一回再生や終端への移動では最後のキーを読み、ループ再生では先頭へ戻ることを確かめる
	 * @param mesh 検証するモデル
	 */
	void TestLastPose(const SkeletalMesh& mesh)
	{
		const int head = mesh.FindNodeIndex("head");
		Require(head >= 0, "Warden must have a head node");

		auto clip = std::make_shared<AnimationClip>();
		clip->ticksPerSecond = 10.0;
		clip->durationTicks = 19.0;
		const Vector3 startPosition(0.0f, 1.0f, 0.0f);
		const Vector3 endPosition(0.0f, 3.0f, 0.0f);
		// 終端とその直前でポーズを分け、正確に最後のキーを読んだか確かめる。
		clip->channels["head"].positions = {
			{ 0.0, startPosition }, { 19.0, startPosition }, { 19.0, endPosition }
		};
		const float duration = static_cast<float>(clip->GetDurationSeconds());
		std::vector<SkeletalMesh::NodeTransform> pose;

		AnimationBlender blender;
		blender.Play(clip);
		blender.Update(duration, 1.0f, true, false);
		blender.EvaluateLocalPose(mesh, pose);
		Require(blender.GetTime() == duration && pose[head].translation == endPosition,
			"One-shot playback must read the exact final pose");

		blender.Play(clip);
		blender.SetNormalizedTime(1.0f);
		blender.Update(0.0f, 1.0f, true, true);
		blender.EvaluateLocalPose(mesh, pose);
		Require(pose[head].translation == endPosition && !blender.HasTrackReachedEnd(0),
			"Seeking to the last pose must hold it until time advances");

		blender.Play(clip);
		blender.Update(duration, 1.0f, true, true);
		blender.EvaluateLocalPose(mesh, pose);
		Require(pose[head].translation == startPosition, "Looping playback must return to the first pose");
	}

	/**
	 * @brief 子孫への変換が、ちょうど自分と子孫の範囲だけに掛かることを全ノードで確かめる
	 *
	 * 子孫を連続した番号の範囲として扱う最適化が、親子関係から求めた部分木と一致することを保証する。
	 * @param mesh 検証するモデル
	 */
	void TestTransformNodeSubtree(const SkeletalMesh& mesh)
	{
		std::vector<Matrix> bindPose;
		mesh.EvaluatePose(nullptr, 0.0f, bindPose);
		const Matrix transform = Matrix::CreateTranslation(1.0f, 2.0f, 3.0f);

		std::vector<Matrix> pose;
		for (int root = 0; root < mesh.GetNodeCount(); ++root)
		{
			pose = bindPose;
			mesh.TransformNodeSubtree(root, transform, pose);
			for (int node = 0; node < mesh.GetNodeCount(); ++node)
			{
				const Matrix expected = IsInSubtree(mesh, root, node) ? bindPose[node] * transform : bindPose[node];
				Require(pose[node] == expected,
					"Subtree of node " + std::to_string(root) + " must transform exactly its descendants, node " + std::to_string(node));
			}
		}

		const int neck = mesh.FindNodeIndex("neck");
		const int head = mesh.FindNodeIndex("head");
		const int chest = mesh.FindNodeIndex("chest");
		Require(neck >= 0 && head >= 0 && chest >= 0, "Warden must have chest, neck and head nodes");
		Require(IsInSubtree(mesh, neck, head) && !IsInSubtree(mesh, neck, chest), "Head must follow the neck, but the chest must not");

		pose = bindPose;
		mesh.TransformNodeSubtree(-1, transform, pose);
		mesh.TransformNodeSubtree(mesh.GetNodeCount(), transform, pose);
		Require(pose == bindPose, "Out-of-range subtree transform must change nothing");
		Require(mesh.FindNodeIndex("no_such_node") == -1, "Unknown node lookup must fail");
	}

	/** @brief 浮動小数点の計算誤差を許して2つの値を比べる */
	bool Near(float actual, float expected, float tolerance = 1.0e-5f)
	{
		return std::fabs(actual - expected) <= tolerance;
	}

	/**
	 * @brief 鉈のボーンへ固定された頂点をボーン行列から復元した位置が、CPUスキニングの結果と一致することを確かめる
	 *
	 * 火花の発生位置は描画用の頂点を読まずにこの復元で求めるため、両者がずれると火花が刃から離れて見える。
	 * また、引きずり歩きでは刃が床に届き、攻撃の振りかぶりでは床から大きく離れることも確かめ、
	 * 「最も低い頂点の高さ」で接地を判定できる前提が実際のモーションで成り立つことを保証する。
	 * @param mesh 検証するモデル
	 * @param dragWalk 鉈を引きずって歩くクリップ
	 * @param attack 鉈を振り上げる攻撃のクリップ
	 */
	void TestNodeVertexPositions(const SkeletalMesh& mesh, const AnimationClip& dragWalk, const AnimationClip& attack)
	{
		std::vector<Vector3> cleaverPositions;
		Require(mesh.CollectNodeVertexPositions("prop_cleaver", 1.0f, cleaverPositions), "Warden must have vertices fixed to prop_cleaver");
		const int cleaver = mesh.FindNodeIndex("prop_cleaver");
		Require(cleaver >= 0, "Warden must have a prop_cleaver node");

		std::vector<Vector3> unused;
		Require(!mesh.CollectNodeVertexPositions("no_such_node", 0.5f, unused) && unused.empty(), "Unknown bone must collect nothing");

		// 影響度1の頂点は鉈のボーンだけで動くため、復元した位置はスキニング結果のいずれかの頂点と一致するはず。
		std::vector<Matrix> pose;
		std::vector<Vertex3D> skinned;
		const float sampleTime = static_cast<float>(dragWalk.GetDurationSeconds() * 0.3);
		mesh.EvaluatePose(&dragWalk, sampleTime, pose);
		mesh.BuildSkinnedVertices(&dragWalk, sampleTime, skinned);
		const Matrix cleaverToModel = pose[cleaver] * mesh.GetGlobalInverse();
		for (std::size_t index = 0; index < cleaverPositions.size(); index += (std::max<std::size_t>)(1, cleaverPositions.size() / 16))
		{
			const Vector3 restored = Vector3::Transform(cleaverPositions[index], cleaverToModel);
			const bool matched = std::any_of(skinned.begin(), skinned.end(), [&](const Vertex3D& vertex)
				{
					return (Vector3(vertex.position) - restored).LengthSquared() < 1.0e-4f;
				});
			Require(matched, "Restored cleaver vertex must match a skinned vertex");
		}

		// モデル空間の床の高さとして、バインドポーズで最も低い頂点（足の裏）を使う。
		std::vector<Vertex3D> bindVertices;
		mesh.BuildSkinnedVertices(nullptr, 0.0f, bindVertices);
		float floorHeight = bindVertices.front().position.y;
		float bodyHeight = floorHeight;
		for (const Vertex3D& vertex : bindVertices)
		{
			floorHeight = (std::min)(floorHeight, vertex.position.y);
			bodyHeight = (std::max)(bodyHeight, vertex.position.y);
		}
		bodyHeight -= floorHeight;

		// クリップ全体を細かく区切り、鉈の最も低い点の高さが取る最小値と最大値を調べる。
		const auto measureLowest = [&](const AnimationClip& clip, float& minimum, float& maximum)
			{
				minimum = FLT_MAX;
				maximum = -FLT_MAX;
				constexpr int SampleCount = 64;
				for (int sample = 0; sample < SampleCount; ++sample)
				{
					mesh.EvaluatePose(&clip, static_cast<float>(clip.GetDurationSeconds() * sample / SampleCount), pose);
					const Matrix toModel = pose[cleaver] * mesh.GetGlobalInverse();
					float lowest = FLT_MAX;
					for (const Vector3& position : cleaverPositions)
					{
						lowest = (std::min)(lowest, Vector3::Transform(position, toModel).y);
					}
					minimum = (std::min)(minimum, lowest - floorHeight);
					maximum = (std::max)(maximum, lowest - floorHeight);
				}
			};
		float walkMinimum, walkMaximum, attackMinimum, attackMaximum;
		measureLowest(dragWalk, walkMinimum, walkMaximum);
		measureLowest(attack, attackMinimum, attackMaximum);
		std::cout << "cleaver vertices=" << cleaverPositions.size() << " body height=" << bodyHeight
			<< " drag walk lowest=[" << walkMinimum << ", " << walkMaximum << "]"
			<< " attack lowest=[" << attackMinimum << ", " << attackMaximum << "]\n";

		// 身長に対する割合で比べ、モデルの単位（cmかmか）に左右されない基準にする。
		Require(walkMinimum < bodyHeight * 0.03f, "Dragged cleaver must reach the floor during the drag walk");
		Require(attackMaximum > bodyHeight * 0.3f, "Cleaver must leave the floor during the attack swing");
	}

	/**
	 * @brief AnimationBlenderがブレンドしたポーズを親子で掛け合わせ、EvaluatePoseの結果と比べられるボーン行列にする
	 * @param mesh ポーズを求めるモデル
	 * @param blender 計算する再生状態
	 * @return ノード番号順のボーン行列
	 */
	std::vector<Matrix> EvaluateBlender(const SkeletalMesh& mesh, const AnimationBlender& blender)
	{
		std::vector<SkeletalMesh::NodeTransform> localPose;
		std::vector<Matrix> pose;
		blender.EvaluateLocalPose(mesh, localPose);
		mesh.BuildModelPose(localPose, pose);
		return pose;
	}

	/** @return ブレンドしている全クリップのウェイトの合計 */
	float SumWeights(const AnimationBlender& blender)
	{
		float total = 0.0f;
		for (int trackIndex = 0; trackIndex < blender.GetTrackCount(); ++trackIndex)
		{
			total += blender.GetTrackWeight(trackIndex);
		}
		return total;
	}

	/**
	 * @brief 1つのクリップだけを再生している間は、EvaluatePoseとまったく同じポーズになることを確かめる
	 *
	 * クロスフェードを導入しても、切り替えていない間の見た目が従来から変わらないことを保証する。
	 * @param mesh 検証するモデル
	 * @param walk 再生するクリップ
	 */
	void TestSingleClipMatchesEvaluatePose(const SkeletalMesh& mesh, const std::shared_ptr<const AnimationClip>& walk)
	{
		AnimationBlender blender;
		blender.Play(walk);
		std::vector<Matrix> expected;
		for (const float step : { 0.0f, 0.37f, 1.1f, 5.0f })
		{
			blender.Update(step, 1.0f, true, true);
			mesh.EvaluatePose(walk.get(), blender.GetTime(), expected);
			Require(EvaluateBlender(mesh, blender) == expected, "Single clip pose must match EvaluatePose after step " + std::to_string(step));
		}
		Require(blender.GetTime() < walk->GetDurationSeconds(), "Looping time must wrap within the clip");

		blender.Play(nullptr);
		mesh.EvaluatePose(nullptr, 0.0f, expected);
		Require(EvaluateBlender(mesh, blender) == expected, "Playing no clip must show the bind pose");
	}

	/**
	 * @brief クロスフェードの開始時は前のクリップ、中間では半分ずつ、完了後は新しいクリップのポーズになることを確かめる
	 * @param mesh 検証するモデル
	 * @param idle 切り替え前のクリップ
	 * @param walk 切り替え後のクリップ
	 */
	void TestCrossFadeEndpoints(
		const SkeletalMesh& mesh,
		const std::shared_ptr<const AnimationClip>& idle,
		const std::shared_ptr<const AnimationClip>& walk)
	{
		AnimationBlender blender;
		blender.Play(idle);
		blender.Update(0.4f, 1.0f, true, true);
		const float idleTime = blender.GetTime();
		std::vector<Matrix> expected;
		mesh.EvaluatePose(idle.get(), idleTime, expected);

		blender.CrossFade(walk, 0.2f);
		Require(blender.IsCrossFading() && blender.GetTrackCount() == 2, "Cross fade must keep the previous clip");
		Require(blender.GetTrackWeight(0) == 1.0f && blender.GetTrackWeight(1) == 0.0f, "Cross fade must start from the previous clip");
		Require(EvaluateBlender(mesh, blender) == expected, "Pose must not jump when a cross fade starts");
		Require(blender.GetClip() == walk.get() && blender.GetTime() == 0.0f, "New clip must start from its beginning");

		// 0.2秒の補間のちょうど中間。両端をなめらかにした進行度でも、中間では0.5になる。
		blender.Update(0.1f, 1.0f, true, true);
		Require(Near(blender.GetTrackWeight(0), 0.5f) && Near(blender.GetTrackWeight(1), 0.5f), "Halfway weights must be equal");
		const float expectedIdleTime = std::fmod(idleTime + 0.1f, static_cast<float>(idle->GetDurationSeconds()));
		Require(Near(blender.GetTrackTime(0), expectedIdleTime), "Previous clip must keep playing while fading out");

		std::vector<SkeletalMesh::NodeTransform> localPose;
		blender.EvaluateLocalPose(mesh, localPose);
		for (const SkeletalMesh::NodeTransform& transform : localPose)
		{
			Require(Near(transform.rotation.Length(), 1.0f), "Blended rotations must be unit quaternions");
		}

		blender.Update(0.1f, 1.0f, true, true);
		Require(!blender.IsCrossFading() && blender.GetTrackCount() == 1, "Fading clip must be dropped once the cross fade completes");
		mesh.EvaluatePose(walk.get(), blender.GetTime(), expected);
		Require(EvaluateBlender(mesh, blender) == expected, "Pose must equal the new clip once the cross fade completes");
	}

	/**
	 * @brief ブレンドした回転が2つの回転の中間になり、符号が逆の表現でも遠回りしないことを確かめる
	 *
	 * 頭だけにキーを持つクリップを作り、期待値を独立に組み立てられるようにする。
	 * @param mesh 検証するモデル
	 */
	void TestBlendInterpolatesBoneTransform(const SkeletalMesh& mesh)
	{
		const int head = mesh.FindNodeIndex("head");
		Require(head >= 0, "Warden must have a head node");

		const auto makeClip = [](const Vector3& position, const Quaternion& rotation)
			{
				auto clip = std::make_shared<AnimationClip>();
				clip->ticksPerSecond = 10.0;
				clip->durationTicks = 20.0;
				AnimationClip::Channel& channel = clip->channels["head"];
				channel.positions = { { 0.0, position } };
				channel.rotations = { { 0.0, rotation } };
				channel.scales = { { 0.0, Vector3::One } };
				return std::shared_ptr<const AnimationClip>(clip);
			};
		const Quaternion quarterTurn = Quaternion::CreateFromAxisAngle(Vector3::UnitY, DirectX::XM_PIDIV2);
		const Quaternion eighthTurn = Quaternion::CreateFromAxisAngle(Vector3::UnitY, DirectX::XM_PIDIV4);
		const std::shared_ptr<const AnimationClip> from = makeClip(Vector3(0.0f, 1.0f, 0.0f), Quaternion::Identity);

		// qと-qは同じ回転なので、どちらの表現をブレンドしても0°と90°の中間の45°になる必要がある。
		for (const Quaternion& target : { quarterTurn, -quarterTurn })
		{
			AnimationBlender blender;
			blender.Play(from);
			blender.CrossFade(makeClip(Vector3(0.0f, 3.0f, 2.0f), target), 0.2f);
			blender.Update(0.1f, 1.0f, true, true);

			std::vector<SkeletalMesh::NodeTransform> localPose;
			blender.EvaluateLocalPose(mesh, localPose);
			const SkeletalMesh::NodeTransform& blended = localPose[head];
			Require(!blended.isBindPose, "Animated node must use the blended components");
			Require(Vector3::Distance(blended.translation, Vector3(0.0f, 2.0f, 1.0f)) < 1.0e-5f, "Blended position must be the midpoint");
			Require(std::fabs(blended.rotation.Dot(eighthTurn)) > 1.0f - 1.0e-6f, "Blended rotation must be halfway along the short arc");
			Require(localPose[mesh.GetParentNodeIndex(head)].isBindPose, "Nodes without keys must keep the loaded bind matrix");
		}
	}

	/**
	 * @brief 補間の途中で切り替えてもポーズが飛ばず、ウェイトを引き継いで次の補間が完了することを確かめる
	 * @param mesh 検証するモデル
	 * @param idle 最初のクリップ
	 * @param walk 1回目の切り替え先
	 * @param run 補間の途中で切り替える2回目の切り替え先
	 */
	void TestInterruptedCrossFade(
		const SkeletalMesh& mesh,
		const std::shared_ptr<const AnimationClip>& idle,
		const std::shared_ptr<const AnimationClip>& walk,
		const std::shared_ptr<const AnimationClip>& run)
	{
		AnimationBlender blender;
		blender.Play(idle);
		blender.CrossFade(walk, 0.4f);
		blender.Update(0.1f, 1.0f, true, true);
		const float idleWeight = blender.GetTrackWeight(0);
		const float walkWeight = blender.GetTrackWeight(1);
		Require(idleWeight > 0.0f && walkWeight > 0.0f, "Both clips must contribute during the first cross fade");
		const std::vector<Matrix> before = EvaluateBlender(mesh, blender);

		blender.CrossFade(run, 0.3f);
		Require(blender.GetTrackCount() == 3, "Interrupting must keep every clip that still contributes");
		Require(Near(blender.GetTrackWeight(0), idleWeight) && Near(blender.GetTrackWeight(1), walkWeight) && blender.GetTrackWeight(2) == 0.0f,
			"Interrupting must start from the current weights");
		const std::vector<Matrix> after = EvaluateBlender(mesh, blender);
		for (size_t node = 0; node < before.size(); ++node)
		{
			Require(NearlyEqual(after[node], before[node]), "Pose must not jump when a cross fade is interrupted, node " + std::to_string(node));
		}

		blender.Update(0.15f, 1.0f, true, true);
		Require(Near(SumWeights(blender), 1.0f) && Near(blender.GetTrackWeight(2), 0.5f), "Weights must stay normalized while fading");
		blender.Update(0.15f, 1.0f, true, true);
		Require(blender.GetTrackCount() == 1 && blender.GetClip() == run.get(), "Interrupted cross fade must finish on the latest clip");
	}

	/**
	 * @brief 切り替えを連打しても、ブレンドするクリップの数が上限を超えず、ウェイトの合計が1に保たれることを確かめる
	 * @param walk 交互に切り替えるクリップ
	 * @param run 交互に切り替えるクリップ
	 */
	void TestTrackLimit(const std::shared_ptr<const AnimationClip>& walk, const std::shared_ptr<const AnimationClip>& run)
	{
		AnimationBlender blender;
		blender.Play(walk);
		for (int count = 0; count < 12; ++count)
		{
			blender.CrossFade(count % 2 == 0 ? run : walk, 0.5f);
			blender.Update(0.05f, 1.0f, true, true);
			Require(static_cast<size_t>(blender.GetTrackCount()) <= AnimationBlender::MaxTracks, "Track count must stay within the limit");
			Require(Near(SumWeights(blender), 1.0f), "Weights must sum to 1 after repeated switching");
		}
	}

	/**
	 * @brief 補間で消えていくクリップは、切り替え前の再生方式（ループ・停止）のまま進むことを確かめる
	 *
	 * 敵は攻撃から戻るとき、ループの設定を先に戻してから切り替えるため、終わった攻撃が先頭から再生し直されないことが必要。
	 * @param attack ループしない単発のクリップ
	 * @param walk ループするクリップ
	 * @param idle 停止中のクリップからの切り替え先
	 */
	void TestFadingClipKeepsPlaybackMode(
		const std::shared_ptr<const AnimationClip>& attack,
		const std::shared_ptr<const AnimationClip>& walk,
		const std::shared_ptr<const AnimationClip>& idle)
	{
		AnimationBlender blender;
		blender.Play(attack);
		const float duration = static_cast<float>(attack->GetDurationSeconds());
		blender.Update(duration + 1.0f, 1.0f, true, false);
		const float endTime = blender.GetTime();
		Require(endTime == duration, "Non-looping clip must stop at its exact end");

		blender.CrossFade(walk, 0.3f);
		blender.Update(0.1f, 1.0f, true, true);
		Require(blender.GetTrackTime(0) == endTime, "Finished one-shot clip must not restart while fading out");
		Require(Near(blender.GetTime(), 0.1f), "New clip must advance from its beginning");

		// 足運びを外部から指定するプレイヤーは停止したまま切り替えるため、停止中も補間だけは進む必要がある。
		blender.Play(walk);
		blender.SetNormalizedTime(0.25f);
		blender.Update(0.0f, 1.0f, false, true);
		const float pausedTime = blender.GetTime();
		Require(Near(pausedTime, static_cast<float>(walk->GetDurationSeconds()) * 0.25f), "Normalized time must map to the clip length");
		blender.CrossFade(idle, 0.2f);
		blender.Update(0.1f, 1.0f, false, true);
		Require(blender.GetTrackTime(0) == pausedTime, "Paused clip must stay paused while fading out");
		Require(Near(blender.GetTrackWeight(1), 0.5f), "Cross fade must progress while paused");

		blender.SetNormalizedTime(1.0f);
		Require(blender.GetTime() == static_cast<float>(idle->GetDurationSeconds()), "Normalized time 1 must reach the exact end");
	}

	/**
	 * @brief イベントの検証用に、キーを持たず長さとイベントだけを持つクリップを作る
	 * @param durationSeconds クリップの長さ（秒）
	 * @param events クリップに置くイベント
	 * @return 作ったクリップ
	 */
	std::shared_ptr<const AnimationClip> MakeEventClip(float durationSeconds, std::vector<AnimationEvent> events)
	{
		auto clip = std::make_shared<AnimationClip>();
		clip->name = "EventTestClip";
		clip->ticksPerSecond = 100.0;
		clip->durationTicks = static_cast<double>(durationSeconds) * clip->ticksPerSecond;
		clip->events = std::make_shared<AnimationEventTable>("", durationSeconds);
		clip->events->GetEvents() = std::move(events);
		clip->events->MarkDirty();
		return clip;
	}

	/**
	 * @brief 名前と時刻だけを指定したイベントを作る
	 * @param time クリップ先頭からの秒数
	 * @param name イベント名。検証では発火したイベントの見分けに使う
	 * @param alwaysFire クロスフェード中にウェイトが最大でなくても発火させるか
	 * @return 作ったイベント
	 */
	AnimationEvent MakeEvent(float time, const char* name, bool alwaysFire = false)
	{
		AnimationEvent animationEvent;
		animationEvent.time = time;
		animationEvent.name = name;
		animationEvent.alwaysFire = alwaysFire;
		return animationEvent;
	}

	/**
	 * @brief 直前のUpdateで発火したイベントの名前を、発火した順に取り出す
	 * @param blender 調べるブレンダー
	 * @return イベント名の一覧
	 */
	std::vector<std::string> FiredNames(const AnimationBlender& blender)
	{
		std::vector<std::string> names;
		for (const AnimationEventInfo& info : blender.GetFiredEvents())
		{
			names.push_back(info.animationEvent.name);
		}
		return names;
	}

	/**
	 * @brief ループするクリップで、通過したイベントが鳴らし漏れも二重発火も無く時刻順に発火することを確かめる
	 *
	 * 先頭（時刻0）、区間の終端ちょうど、ループの継ぎ目、1フレームで1周以上進んだ場合、停止中、時刻を飛ばした場合を調べる。
	 */
	void TestEventsFireWhenPassed()
	{
		// 一覧の並びが時刻順でなくても、発火は時刻順になる必要がある。
		const std::shared_ptr<const AnimationClip> clip = MakeEventClip(1.0f, { MakeEvent(0.9f, "Late"), MakeEvent(0.0f, "Start"), MakeEvent(0.5f, "Mid") });
		const std::vector<std::string> none;
		AnimationBlender blender;
		blender.Play(clip);

		blender.Update(0.25f, 1.0f, true, true);
		Require(FiredNames(blender) == std::vector<std::string>{ "Start" }, "Event at time 0 must fire when playback starts");
		blender.Update(0.25f, 1.0f, true, true);
		Require(FiredNames(blender) == std::vector<std::string>{ "Mid" }, "Event exactly at the reached time must fire");
		blender.Update(0.25f, 1.0f, true, true);
		Require(FiredNames(blender) == none, "Event already fired must not fire again");
		blender.Update(0.5f, 1.0f, true, true);
		Require(FiredNames(blender) == std::vector<std::string>{ "Late", "Start" }, "Wrapping must fire the end of the loop, then its start");
		Require(Near(blender.GetTime(), 0.25f), "Looping clip must wrap its time");

		blender.Update(0.0f, 1.0f, true, true);
		Require(FiredNames(blender) == none, "Zero time step must not fire events");
		blender.Update(2.5f, 1.0f, true, true);
		Require(FiredNames(blender) == std::vector<std::string>{ "Start", "Mid", "Late" }, "Advancing more than a loop must fire each event once");
		blender.Update(0.3f, 1.0f, false, true);
		Require(FiredNames(blender) == none, "Paused clip must not fire events");

		// 外部から時刻を飛ばした区間は通過していないので、Midも先頭のStartも鳴らない。
		blender.Play(clip);
		blender.SetNormalizedTime(0.6f);
		blender.Update(0.1f, 1.0f, true, true);
		Require(FiredNames(blender) == none, "Time skipped by SetNormalizedTime must not fire events");
	}

	/**
	 * @brief ループしないクリップの終端ちょうどのイベントが、止まった後も繰り返さず1度だけ発火することを確かめる
	 */
	void TestNonLoopingEndEventFiresOnce()
	{
		const std::shared_ptr<const AnimationClip> clip = MakeEventClip(1.0f, { MakeEvent(0.5f, "Mid"), MakeEvent(1.0f, "End") });
		AnimationBlender blender;
		blender.Play(clip);
		blender.Update(0.6f, 1.0f, true, false);
		Require(FiredNames(blender) == std::vector<std::string>{ "Mid" }, "Event before the end must fire");
		blender.Update(0.6f, 1.0f, true, false);
		Require(FiredNames(blender) == std::vector<std::string>{ "End" }, "Event exactly at the end must fire when reaching the end");
		blender.Update(0.6f, 1.0f, true, false);
		Require(FiredNames(blender).empty(), "Stopped clip must not repeat its end event");
	}

	/**
	 * @brief クロスフェード中、通常のイベントは最も重いクリップからだけ、alwaysFireのイベントは全クリップから発火することを確かめる
	 */
	void TestCrossFadeFiresDominantClipEvents()
	{
		const std::shared_ptr<const AnimationClip> first = MakeEventClip(1.0f, { MakeEvent(0.1f, "A"), MakeEvent(0.12f, "AHit", true), MakeEvent(0.5f, "ALate") });
		const std::shared_ptr<const AnimationClip> second = MakeEventClip(1.0f, { MakeEvent(0.05f, "B"), MakeEvent(0.06f, "BAlways", true), MakeEvent(0.4f, "BLate") });
		AnimationBlender blender;
		blender.Play(first);
		blender.Update(0.05f, 1.0f, true, true);
		Require(FiredNames(blender).empty(), "No event must fire before its time");

		// 補間の序盤は消えていく側が重いため、新しいクリップの通常のイベントは鳴らず、alwaysFireだけが鳴る。
		blender.CrossFade(second, 1.0f);
		blender.Update(0.1f, 1.0f, true, true);
		Require(FiredNames(blender) == std::vector<std::string>{ "A", "AHit", "BAlways" },
			"Only the heaviest clip must fire normal events, and always-fire events must fire from every clip");
		const AnimationEventInfo& lightEvent = blender.GetFiredEvents().back();
		Require(lightEvent.clip == second.get() && Near(lightEvent.weight, 0.028f), "Fired event must carry its clip and weight");

		// 補間の後半は新しいクリップが最も重くなり、消えていく側の通常のイベントは鳴らなくなる。
		blender.Update(0.5f, 1.0f, true, true);
		Require(FiredNames(blender) == std::vector<std::string>{ "BLate" }, "Normal events must switch to the new clip once it is heavier");
	}

	/**
	 * @brief クリップごとの再生速度が全体の速度と掛け合わされ、補間で消えていくクリップは自分の速度を保つことを確かめる
	 */
	void TestPerTrackSpeed()
	{
		const std::shared_ptr<const AnimationClip> first = MakeEventClip(1.0f, { MakeEvent(0.5f, "Half") });
		const std::shared_ptr<const AnimationClip> second = MakeEventClip(1.0f, {});
		AnimationBlender blender;

		blender.Play(first, 2.0f);
		blender.Update(0.25f, 1.0f, true, true);
		Require(Near(blender.GetTime(), 0.5f), "Clip speed must scale the playback time");
		Require(FiredNames(blender) == std::vector<std::string>{ "Half" }, "Events must fire at the scaled playback time");

		blender.SetSpeed(0.5f);
		blender.Update(0.1f, 2.0f, true, true);
		Require(Near(blender.GetTime(), 0.6f), "Clip speed must multiply the shared playback speed");

		// 消えていく側は切り替え前の速さのまま進み、新しいクリップは指定した速さで進む。
		blender.CrossFade(second, 0.3f, 1.5f);
		blender.Update(0.1f, 1.0f, true, true);
		Require(Near(blender.GetTrackTime(0), 0.65f) && Near(blender.GetTrackSpeed(0), 0.5f), "Fading clip must keep its own speed");
		Require(Near(blender.GetTrackTime(1), 0.15f) && Near(blender.GetTrackSpeed(1), 1.5f), "New clip must play at its own speed");

		// 逆再生は扱わないため、負の速度は停止として扱う。
		blender.SetSpeed(-1.0f);
		const float stoppedTime = blender.GetTime();
		blender.Update(0.1f, 1.0f, true, true);
		Require(blender.GetTrackSpeed(1) == 0.0f && blender.GetTime() == stoppedTime, "Negative speed must stop the clip instead of reversing it");
	}

	/**
	 * @brief イベントの保存先の名前付けと、JSONへの書き出し・読み込みで内容が失われないことを確かめる
	 */
	void TestEventTableSaveLoad()
	{
		Require(AnimationEventTable::MakeFilePath("assets/Animation/Enemy/Clip_v26.fbx") == "assets/Animation/Enemy/Clip_v26.events.json",
			"Event file must sit next to the clip with the .events.json extension");

		const std::filesystem::path filePath = std::filesystem::temp_directory_path() / "SkeletalMeshTests.events.json";
		AnimationEventTable table(filePath.generic_string());
		AnimationEvent detailed = MakeEvent(104.0f / 60.0f, "PlaySE", true);
		detailed.stringParameter = "CuttingA";
		detailed.floatParameter = 0.5f;
		detailed.intParameter = 3;
		table.GetEvents() = { MakeEvent(3.0f, "Later"), detailed };
		table.MarkDirty();
		Require(table.Save() && !table.IsDirty(), "Event table must save and clear its dirty flag");
		Require(table.GetEvents().front().name == "Later", "Saving must not reorder the events being edited");

		AnimationEventTable loaded(filePath.generic_string());
		Require(loaded.Load(), "Saved event table must load");
		const std::vector<AnimationEvent>& events = loaded.GetEvents();
		Require(events.size() == 2 && events[0].name == "PlaySE" && events[1].name == "Later", "Saved events must be in time order");
		// フレームの区切りに置いたイベントが1フレームずれないよう、時刻はfloatの値がそのまま戻る必要がある。
		Require(events[0].time == 104.0f / 60.0f, "Event time must round-trip exactly");
		Require(events[0].stringParameter == "CuttingA" && events[0].floatParameter == 0.5f && events[0].intParameter == 3 && events[0].alwaysFire,
			"Event parameters must round-trip");
		std::filesystem::remove(filePath);

		AnimationEventTable missing((std::filesystem::temp_directory_path() / "SkeletalMeshTestsMissing.events.json").generic_string());
		Require(!missing.Load() && missing.GetEvents().empty(), "Missing event file must leave the table empty");
	}

	/**
	 * @brief 不正な行だけを除き、Hitboxも未知の区間も点として通知しないことを確かめる
	 * @details
	 * - 壊れた行を正常な点と区間の間に入れ、点の順序と有効な開始・終了を調べる
	 * - 連続攻撃の区間を順不同で登録し、開始前・切れ目・終了後に正しい区間が選ばれることを確かめる
	 * - 重なり、長さ0、有限でない長さを編集で作り、読み込みと同じ検証が働くことを確かめる
	 */
	void TestEventRangeValidation()
	{
		const std::filesystem::path path = std::filesystem::temp_directory_path() / "SkeletalMeshTestsRanges.events.json";
		std::ofstream(path) << R"({"Events":[{"Name":"Before","Time":0},{"Name":"BadType","Time":"1"},
			{"Name":"Hitbox","Time":0.25,"Duration":0.25},{"Name":"BadDuration","Time":0,"Duration":false},
			{"Name":"Negative","Time":0,"Duration":-1},{"Name":"PastEnd","Time":0.75,"Duration":0.5},
			{"Name":"Huge","Time":1e100},{"Name":"Other","Time":0.4,"Duration":0.1,"AlwaysFire":true},
			{"Name":"After","Time":1}]})";
		auto clip = std::make_shared<AnimationClip>();
		clip->ticksPerSecond = 60;
		clip->durationTicks = 60;
		clip->events = std::make_shared<AnimationEventTable>(path.generic_string(), 1.0f);
		AnimationEventTable& table = *clip->events;
		Require(table.Load() && table.GetEvents().size() == 4, "Bad rows must not discard valid neighbours");
		Require(table.GetHitboxRange() && table.GetHitboxRange()->start == 0.25f &&
			table.GetHitboxRange()->end == 0.5f, "Hitbox interval must preserve both endpoints");
		Require(table.Save() && table.Load() && table.GetHitboxRange() &&
			table.GetHitboxRange()->end == 0.5f, "Hitbox Duration must round-trip");
		AnimationBlender blender;
		blender.Play(clip);
		blender.Update(1.0f, 1.0f, true, false);
		Require(FiredNames(blender) == std::vector<std::string>{"Before", "After"}, "Only point events may fire");
		AnimationEvent secondSwing = MakeEvent(0.625f, HitboxEventName);
		secondSwing.duration = 0.125f;
		table.GetEvents().insert(table.GetEvents().begin(), secondSwing);
		table.MarkDirty();
		// 現行の攻撃は1クリップにつき1区間。複数あるときは編集順に関係なく武器を無効にする。
		Require(!table.GetHitboxRange(), "Disjoint duplicate Hitbox intervals must disable the weapon");
		const std::size_t eventCount = table.GetEvents().size();
		Require(table.Save() && table.Load() && table.GetEvents().size() == eventCount && !table.GetHitboxRange(),
			"Duplicate intervals must survive a round trip without enabling the weapon");
		AnimationEvent adjacentSwing = MakeEvent(0.5f, HitboxEventName);
		adjacentSwing.duration = 0.125f;
		table.GetEvents().push_back(adjacentSwing);
		table.MarkDirty();
		Require(!table.GetHitboxRange(), "Adjacent duplicate Hitbox intervals must disable the weapon");
		table.GetEvents().back().time = 0.375f;
		table.MarkDirty();
		Require(!table.GetHitboxRange(), "Overlapping Hitbox intervals must disable the weapon");
		table.GetEvents() = {secondSwing};
		table.MarkDirty();
		Require(table.GetHitboxRange() && table.GetHitboxRange()->start == 0.625f && table.GetHitboxRange()->end == 0.75f,
			"Keeping one interval must restore the weapon");
		table.GetEvents() = {MakeEvent(0.0f, HitboxEventName), MakeEvent(0.0f, "Point")};
		table.MarkDirty();
		blender.Play(clip);
		blender.Update(0.1f, 1.0f, true, false);
		Require(!table.GetHitboxRange() && FiredNames(blender) == std::vector<std::string>{"Point"},
			"A zero-length Hitbox must not fire");
		table.GetEvents()[0].duration = std::numeric_limits<float>::quiet_NaN();
		table.MarkDirty();
		Require(table.GetEvents().size() == 1 && table.GetEvents()[0].name == "Point", "Reject non-finite edits");
		std::filesystem::remove(path);
	}

	/**
	 * @brief 既存5クリップの点イベントが保存と読み直しを経ても同じ時刻・引数・順序で届くことを確かめる
	 * @details
	 * - 実アセットをロードして隣接JSONを作業用ファイルへ複製する
	 * - 元と保存後の両クリップを1周再生し、実際に届いた点を照合する
	 */
	void TestShippedEventRoundTrip()
	{
		const std::filesystem::path copy = std::filesystem::temp_directory_path() / "SkeletalMeshTestsPoints.events.json";
		for (const char* key : {"Warden_DragWalk_v30", "Warden_DragStride_v30", "Warden_Kitchen_Work_Loop_v26",
			"Warden_LongStride_v26", "Warden_Walk_v26"})
		{
			const std::shared_ptr<const AnimationClip> clip = ResourceManager::LoadAnimation(AssetRegistry::GetInstance().GetAnimationPath(key));
			Require(clip && clip->events && !clip->events->GetEvents().empty(), key);
			const float duration = static_cast<float>(clip->GetDurationSeconds());
			std::filesystem::copy_file(clip->events->GetFilePath(), copy, std::filesystem::copy_options::overwrite_existing);
			auto saved = std::make_shared<AnimationClip>(*clip);
			saved->events = std::make_shared<AnimationEventTable>(copy.generic_string(), duration);
			Require(saved->events->Load() && saved->events->Save() && saved->events->Load(), "Read-save-read");
			const nlohmann::json json = nlohmann::json::parse(std::ifstream(copy));
			for (const nlohmann::json& event : json.at("Events"))
			{
				Require(!event.contains("Duration"), "Keep Duration absent for existing points");
			}
			AnimationBlender before, after;
			before.Play(clip);
			after.Play(saved);
			before.Update(duration, 1.0f, true, true);
			after.Update(duration, 1.0f, true, true);
			const std::vector<AnimationEventInfo>& expected = before.GetFiredEvents();
			const std::vector<AnimationEventInfo>& actual = after.GetFiredEvents();
			Require(actual.size() == expected.size() && actual.size() == json.at("Events").size(), "Point count");
			for (size_t i = 0; i < actual.size(); ++i)
			{
				const AnimationEvent& actualEvent = actual[i].animationEvent;
				const AnimationEvent& expectedEvent = expected[i].animationEvent;
				Require(actualEvent.time == expectedEvent.time && actualEvent.name == expectedEvent.name && actualEvent.stringParameter == expectedEvent.stringParameter &&
					actualEvent.floatParameter == expectedEvent.floatParameter && actualEvent.intParameter == expectedEvent.intParameter && actualEvent.alwaysFire == expectedEvent.alwaysFire,
					"Point notification changed after saving");
			}
		}
		std::filesystem::remove(copy);
	}

	/**
	 * @brief クリップ固有のtick換算と、半開区間の保存精度を確かめる
	 * @details
	 * - 整数と非整数のtickレートで、各tickを秒にしても同じ番号へ戻ることを確かめる
	 * - 攻撃の区間と開始点を重ねて保存し、終了側のtickまで読み戻す
	 */
	void TestEventEditorTicks()
	{
		AnimationClip clip;
		clip.durationTicks = 150.0;
		for (double rate : {24.0, 29.97, 60.0})
		{
			clip.ticksPerSecond = rate;
			for (int tick = 0; tick <= 150; ++tick)
			{
				const float seconds = AnimationEventEditor::TickToSeconds(tick, clip);
				Require(AnimationEventEditor::SecondsToTick(seconds, clip) == tick, "Tick must survive a seconds round trip");
			}
		}
		const std::filesystem::path path = std::filesystem::temp_directory_path() / "SkeletalMeshTestsTicks.events.json";
		AnimationEventTable table(path.generic_string(), static_cast<float>(clip.GetDurationSeconds()));
		AnimationEvent range = MakeEvent(AnimationEventEditor::TickToSeconds(40, clip), HitboxEventName);
		const float end = AnimationEventEditor::TickToSeconds(52, clip);
		range.duration = end - range.time;
		table.GetEvents() = { MakeEvent(range.time, "Point"), range };
		table.MarkDirty();
		Require(table.Save() && table.Load() && table.GetHitboxRange(), "Save and restore the editor band");
		const AnimationTimeRange& saved = *table.GetHitboxRange();
		Require(saved.start == range.time && saved.end == end && AnimationEventEditor::SecondsToTick(saved.end, clip) == 52,
			"Saved seconds must preserve the exclusive end tick");
		std::filesystem::remove(path);
	}

	/**
	 * @brief 同じ時刻に置いた帯と点を、エディターの実際のマウス入力で別々に扱えることを確かめる
	 * @details
	 * - 上段の帯を押してシークし、点と区間の時刻が保存されたままか調べる
	 * - 下段で点をドラッグし、点だけが別のtickへ移動することを確かめる
	 */
	void TestEventTimelineInput()
	{
		ImGuiContext* context = ImGui::CreateContext();
		ImGuiIO& io = ImGui::GetIO();
		io.IniFilename = nullptr;
		io.DisplaySize = ImVec2(800, 600);
		unsigned char* pixels;
		int width, height;
		io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);
		AnimationClip clip;
		clip.ticksPerSecond = 100;
		clip.durationTicks = 100;
		clip.events = std::make_shared<AnimationEventTable>("", 1.0f);
		AnimationEvent range = MakeEvent(0.2f, HitboxEventName);
		range.duration = 0.4f;
		clip.events->GetEvents() = { MakeEvent(0.2f, "Point"), range };
		clip.events->MarkDirty();
		AnimationEventEditor editor;
		ImVec2 origin;
		float timelineWidth = 0.0f;
		float seek = -1.0f;
		auto draw = [&]()
		{
			ImGui::NewFrame();
			ImGui::SetNextWindowPos(ImVec2(20, 20));
			ImGui::SetNextWindowSize(ImVec2(650, 500));
			ImGui::Begin("TimelineInput", nullptr, ImGuiWindowFlags_NoTitleBar);
			// 先頭の時刻表示の直下がタイムライン。フォントサイズやウィンドウ余白に依存しない位置を使う。
			origin = ImGui::GetCursorScreenPos();
			origin.y += ImGui::GetTextLineHeightWithSpacing();
			timelineWidth = ImGui::GetContentRegionAvail().x;
			const bool requested = editor.Draw(clip, 0.0f, false, seek);
			ImGui::End();
			ImGui::Render();
			return requested;
		};
		draw();
		io.AddMousePosEvent(origin.x + timelineWidth * 0.2f, origin.y + 4.0f);
		draw();
		io.AddMouseButtonEvent(0, true);
		// マウス座標はピクセルに丸められる。1ピクセル程度の丸めを許して同じ時刻を選んだことを確かめる。
		Require(draw() && std::abs(seek - 0.2f) < 0.003f, "Band click must seek even at a point marker");
		io.AddMouseButtonEvent(0, false);
		draw();
		io.AddMousePosEvent(origin.x + timelineWidth * 0.2f, origin.y + 23.0f);
		draw();
		io.AddMouseButtonEvent(0, true);
		draw();
		io.AddMousePosEvent(origin.x + timelineWidth * 0.4f, origin.y + 23.0f);
		draw();
		io.AddMouseButtonEvent(0, false);
		draw();
		const std::vector<AnimationEvent>& events = clip.events->GetEvents();
		Require(AnimationEventEditor::SecondsToTick(events[0].time, clip) == 40 &&
			events[1].time == range.time && events[1].duration == range.duration, "Dragging a point must preserve its overlapping band");
		ImGui::DestroyContext(context);
	}

	/**
	 * @brief ResourceManagerで読み込んだ調理クリップが、隣のJSONから包丁の音と、肉から血を出すChopのイベントを持つことを確かめる
	 * @param cook 調理クリップ
	 */
	void TestClipLoadsEventFile(const AnimationClip& cook)
	{
		Require(cook.events != nullptr, "Clips loaded through ResourceManager must have an event table");
		std::vector<AnimationEvent> sounds;
		std::vector<AnimationEvent> chops;
		for (const AnimationEvent& animationEvent : cook.events->GetEvents())
		{
			if (animationEvent.name == PlaySEEventName)
			{
				sounds.push_back(animationEvent);
			}
			else if (animationEvent.name == ChopEventName)
			{
				chops.push_back(animationEvent);
			}
		}
		Require(sounds.size() == 4, "Cooking clip must have four chop sounds");
		for (std::size_t index = 0; index < sounds.size(); ++index)
		{
			// 1ループに4回なので、AとBを交互に置けばループをまたいでも交互の順が保たれる。
			const char* expectedSound = "CuttingB";
			if (index % 2 == 0)
			{
				expectedSound = "CuttingA";
			}
			Require(sounds[index].stringParameter == expectedSound, "Chop sounds must alternate CuttingA and CuttingB");
		}

		// 肉から出る血と包丁の音がずれないよう、Chopは音と同じ時刻に1つずつ置く。
		Require(chops.size() == sounds.size(), "Cooking clip must have a Chop event for each chop sound");
		for (std::size_t index = 0; index < chops.size(); ++index)
		{
			Require(chops[index].time == sounds[index].time, "Chop events must fire with the chop sounds");
		}
	}

	/**
	 * @brief Captiveに追加した指の中間・先端ボーンが、エンジンで既存クリップと一緒に使えることを確かめる
	 * @param assets Captiveのモデルと既存クリップを解決するアセット一覧
	 * @details
	 * - モデルを読み込み、既存の頂点数とインデックス数、追加後のノード数を確認する。
	 * - 左右の指ごとに親子関係とボーンウェイトを確認し、追加ボーンの親に対するバインドポーズを記録する。
	 * - 既存クリップのサンプルで、追加ボーンがバインドポーズのまま親ボーンに追従することを確認する。
	 * - 各ボーンに同じ平行移動を適用し、CPUスキニング後の頂点からボーンウェイトの合計を確認する。
	 */
	void TestCaptiveFingerJoints(const AssetRegistry& assets)
	{
		const std::string modelPath = assets.GetModelPath("Captive_Mesh");
		const std::shared_ptr<SkeletalMesh> mesh = ResourceManager::LoadSkeletalMesh(modelPath, std::filesystem::path(modelPath).parent_path().generic_string());
		Require(mesh != nullptr, "Captive finger-joint mesh must load");

		// Assimpは31本の旧ボーンに加えてルート、アーマチュア、2つのメッシュのノードも登録する。
		constexpr int OriginalNodeCount = 35;
		constexpr int NewFingerBoneCount = 20;
		Require(mesh->GetNodeCount() == OriginalNodeCount + NewFingerBoneCount, "Captive must add 20 nodes for the finger joints");
		Require(mesh->GetVertices().size() == 3261 && mesh->GetIndices().size() == 15450,
			"Captive finger joints must keep imported vertex and index counts");

		std::vector<int> addedBones;
		std::vector<Matrix> bindLocal;
		std::vector<Vector3> affectedVertices;
		for (const std::string_view side : { ".L", ".R" })
		{
			const int hand = mesh->FindNodeIndex("Hand" + std::string(side));
			Require(hand >= 0, "Captive hand must keep its node name");
			for (const std::string_view finger : { "Thumb", "Index", "Middle", "Ring", "Pinky" })
			{
				const std::string base(finger);
				const int first = mesh->FindNodeIndex(base + std::string(side));
				const int second = mesh->FindNodeIndex(base + "2" + std::string(side));
				const int third = mesh->FindNodeIndex(base + "3" + std::string(side));
				Require(first >= 0 && second >= 0 && third >= 0, "Captive finger must have three bones: " + base);
				Require(mesh->GetParentNodeIndex(first) == hand && mesh->GetParentNodeIndex(second) == first &&
					mesh->GetParentNodeIndex(third) == second, "Captive finger bones must form one chain: " + base);
				for (const int node : { second, third })
				{
					const std::string& name = mesh->GetNodeName(node);
					Require(mesh->CollectNodeVertexPositions(name, 0.0f, affectedVertices), "Captive finger bone must affect skin vertices: " + name);
					addedBones.push_back(node);
					// エンジンの行ベクトルの規約で、モデル空間のバインドポーズを親ボーン基準に戻す。
					const Matrix parent = mesh->GetBindNodeMatrix(mesh->GetParentNodeIndex(node));
					bindLocal.push_back(mesh->GetBindNodeMatrix(node) * parent.Invert());
				}
			}
		}

		std::vector<Matrix> pose;
		for (const char* key : { "Captive_Idle_v01", "Captive_Walk_v01", "Captive_Run_v01",
			"Captive_Lower_v01", "Captive_CrouchIdle_v01", "Captive_CrouchWalk_v01" })
		{
			const std::shared_ptr<const AnimationClip> clip = ResourceManager::LoadAnimation(assets.GetAnimationPath(key));
			Require(clip && clip->IsValid(), std::string("Captive clip must load: ") + key);
			for (const float phase : { 0.0f, 0.25f, 0.5f, 0.75f })
			{
				mesh->EvaluatePose(clip.get(), static_cast<float>(clip->GetDurationSeconds() * phase), pose);
				for (std::size_t index = 0; index < addedBones.size(); ++index)
				{
					const int node = addedBones[index];
					const Matrix expected = bindLocal[index] * pose[mesh->GetParentNodeIndex(node)];
					Require(NearlyEqual(pose[node], expected),
						std::string("Unkeyed finger bone must follow the animated parent: ") + key + " / " + mesh->GetNodeName(node));
				}
			}
		}

		std::vector<Matrix> boneMatrices;
		mesh->BuildBoneMatrices(pose, boneMatrices);
		const Vector3 offset(1.0f, 2.0f, 3.0f);
		// 同じ変換を全ボーンに掛けると、ウェイト合計が1の頂点だけが変換をそのまま受ける。
		std::fill(boneMatrices.begin(), boneMatrices.end(), Matrix::CreateTranslation(offset));
		std::vector<Vertex3D> translated;
		mesh->SkinVertices(boneMatrices, translated);
		const std::vector<Vertex3D>& vertices = mesh->GetVertices();
		Require(translated.size() == vertices.size(), "Captive skinning must keep every vertex");
		for (std::size_t index = 0; index < vertices.size(); ++index)
		{
			const Vector3 expected = Vector3(vertices[index].position) + offset;
			const float difference = (Vector3(translated[index].position) - expected).Length();
			Require(difference <= 1.0e-4f * (std::max)(1.0f, expected.Length()),
				"Captive skin weights must add up to one at vertex " + std::to_string(index));
		}
	}
}

/** @brief スケルタルメッシュのポーズ計算・スキニング・部分木の変換を検証する */
int main()
{
	const std::filesystem::path projectDir = std::filesystem::current_path();
	try
	{
		// テクスチャの読み込みにD3Dデバイスが必要なため、モデルより先に初期化する。
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		AssetRegistry& assets = AssetRegistry::GetInstance();

		const std::string meshPath = assets.GetModelPath("Warden_Mesh");
		const std::shared_ptr<SkeletalMesh> mesh = ResourceManager::LoadSkeletalMesh(meshPath, std::filesystem::path(meshPath).parent_path().generic_string());
		Require(mesh != nullptr, "Warden mesh must load");
		const std::shared_ptr<const AnimationClip> walk = ResourceManager::LoadAnimation(assets.GetAnimationPath("Warden_DragWalk_v30"));
		Require(walk != nullptr && walk->IsValid() && walk->GetDurationSeconds() > 0.0, "Warden walk clip must load");

		const std::shared_ptr<const AnimationClip> idle = ResourceManager::LoadAnimation(assets.GetAnimationPath("Warden_Idle_v26"));
		const std::shared_ptr<const AnimationClip> run = ResourceManager::LoadAnimation(assets.GetAnimationPath("Warden_DragStride_v30"));
		const std::shared_ptr<const AnimationClip> attack = ResourceManager::LoadAnimation(assets.GetAnimationPath("Warden_Player_Overhead_v26"));
		Require(idle && run && attack, "Warden idle, run and attack clips must load");
		const std::shared_ptr<const AnimationClip> cook = ResourceManager::LoadAnimation(assets.GetAnimationPath("Warden_Kitchen_Work_Loop_v26"));
		Require(cook != nullptr, "Warden cooking clip must load");

		TestSplitPipelineMatchesBuild(*mesh, *walk);
		TestBindPose(*mesh);
		TestKeyInterpolation(*mesh);
		TestLastPose(*mesh);
		TestTransformNodeSubtree(*mesh);
		TestSingleClipMatchesEvaluatePose(*mesh, walk);
		TestCrossFadeEndpoints(*mesh, idle, walk);
		TestBlendInterpolatesBoneTransform(*mesh);
		TestInterruptedCrossFade(*mesh, idle, walk, run);
		TestTrackLimit(walk, run);
		TestFadingClipKeepsPlaybackMode(attack, walk, idle);
		TestEventsFireWhenPassed();
		TestNonLoopingEndEventFiresOnce();
		TestCrossFadeFiresDominantClipEvents();
		TestPerTrackSpeed();
		TestEventTableSaveLoad();
		TestEventRangeValidation();
		TestShippedEventRoundTrip();
		TestEventEditorTicks();
		TestEventTimelineInput();
		TestClipLoadsEventFile(*cook);
		TestNodeVertexPositions(*mesh, *walk, *attack);
		TestCaptiveFingerJoints(assets);

		std::cout << "PASS: split skinning pipeline, bind pose, key interpolation and wrapping, subtree transforms, "
			"single clip playback, cross fade endpoints, bone blending, interrupted cross fade, track limit, fading playback mode, "
			"event firing, non-looping end event, cross fade events, per-clip speed, event file round trip, clip event file, "
			"node vertex positions, Captive finger joints\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << "FAIL: " << error.what() << '\n';
		std::cerr.flush();
		std::_Exit(1);
	}
}
