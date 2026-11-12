#include "Asset/AssetRegistry.h"
#include "Renderer.h"
#include "ResourceManager.h"
#include "SkeletalMesh.h"
#include "TestSupport.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace DirectX::SimpleMath;

namespace
{
	/**
	 * @brief 2つの行列が誤差の範囲で一致するか調べる
	 *
	 * 骨格の単位（cmかmか）で移動成分の大きさが変わっても同じ基準で比べられるよう、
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
	 * @brief クリップ無しで求めた姿勢が、読み込み時に保持したバインドポーズと一致することを確かめる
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
		// 2.5秒＝25tickは長さ20tickで折り返して5tickになり、中間と同じ姿勢になる。
		expectHead(2.5f, (startPosition + endPosition) * 0.5f, halfRotation, "the wrapped time");

		Require(std::fabs(clip.GetDurationSeconds() - 2.0) < 1.0e-9, "Duration must convert ticks to seconds");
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
}

/** @brief スケルタルメッシュの姿勢計算・スキニング・部分木の変換を検証する */
int main()
{
	const auto projectDir = std::filesystem::current_path();
	try
	{
		// テクスチャの読み込みにD3Dデバイスが必要なため、モデルより先に初期化する。
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		auto& assets = AssetRegistry::GetInstance();

		const std::string meshPath = assets.GetModelPath("Warden_Mesh_v26");
		const auto mesh = ResourceManager::LoadSkeletalMesh(meshPath, std::filesystem::path(meshPath).parent_path().generic_string());
		Require(mesh != nullptr, "Warden mesh must load");
		const auto walk = ResourceManager::LoadAnimation(assets.GetModelPath("Warden_Walk_v26"));
		Require(walk != nullptr && walk->IsValid() && walk->GetDurationSeconds() > 0.0, "Warden walk clip must load");

		TestSplitPipelineMatchesBuild(*mesh, *walk);
		TestBindPose(*mesh);
		TestKeyInterpolation(*mesh);
		TestTransformNodeSubtree(*mesh);

		std::cout << "PASS: split skinning pipeline, bind pose, key interpolation and wrapping, subtree transforms\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << "FAIL: " << error.what() << '\n';
		std::cerr.flush();
		std::_Exit(1);
	}
}
