#include "System/Animation/HumanoidRig.h"
#include "Animation/Animator.h"
#include "Asset/AssetRegistry.h"
#include "GameObject.h"
#include "Renderer.h"
#include "ResourceManager.h"
#include "SkeletalMeshRenderer.h"
#include "SkeletalMesh.h"
#include "TestSupport.h"
#include "imgui.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <nlohmann/json.hpp>

/** @brief ボーンマッピングの推測、保存、本番の参照経路を確認するテストをまとめる */
namespace
{
	using Bone = HumanBone;
	namespace fs = std::filesystem;

	/** @brief テスト用または配布モデルを本番の読み込み経路で開いて推測する */
	HumanoidRig GuessFile(const fs::path& path)
	{
		SkeletalMesh mesh;
		Require(mesh.Load(path.string(), path.parent_path().string() + "/"), "Load model: " + path.string());
		return HumanoidRig::Guess(mesh);
	}

	/** @brief モデルの元の表記が保存され、ノードの検索にも使えることを確かめる */
	void Expect(const HumanoidRig& rig, Bone role, const std::string& name)
	{
		const std::string* actual = rig.FindNodeName(role);
		Require(actual && *actual == name, "Expected bone: " + name);
	}

	/** @brief 左右とツイストボーンを含め、配布モデルの全役割を照合する */
	void CheckModel(const HumanoidRig& rig, const std::vector<std::string>& names)
	{
		for (size_t i = 0; i < names.size(); ++i)
		{
			const Bone role = static_cast<Bone>(i);
			if (names[i].empty()) Require(!rig.FindNodeName(role), "Unexpected twist assignment");
			else Expect(rig, role, names[i]);
		}
	}

	/**
	 * @brief 左右の表記が混在し、別の枝にも前腕や指の候補があるモデルから役割を推測する
	 * @param directory 階層を検証する一時モデルの置き場所
	 * @details
	 * - 左右の腕、指、脚の候補が混在する階層を書き出し、本番の読み込み経路でボーンマッピングを推測する。
	 * - 祖先のボーンで候補が特定できる役割と、候補が複数あって特定できない役割を確認する。
	 */
	void TestBranches(const fs::path& directory)
	{
		const std::filesystem::path path = directory / "branches.x";
		std::ofstream(path) << R"(xof 0303txt 0032
Frame Root {
 Frame LeftUpperLeg { Frame LeftLowerLeg { Frame LeftAnkle {} } }
 Frame RightUpperLeg { Frame RightLowerLeg { Frame RightAnkle {} } }
 Frame RightFoot {}
 Frame LeftUpperArm {
  Frame Forearm_L {
   Frame LeftHand {}
   Frame Wrist_L {}
  }
 }
 Frame UpperArm_R {
  Frame LeftForearm {}
  Frame RightForearm {
   Frame Hand_R {
    Frame Thumb_R { Frame Thumb2_R { Frame Thumb3_R {} } }
    Frame Index_R { Frame Index_2_R {} }
    Frame Middle_R { Frame Index2_R {} }
   }
  }
 }
 Mesh Triangle {
  3;0;0;0;,1;0;0;,0;1;0;;
  1;3;0,1,2;;
 }
}
)";
		const HumanoidRig rig = GuessFile(path);
		Expect(rig, Bone::LeftUpperArm, "LeftUpperArm");
		Expect(rig, Bone::LeftLowerArm, "Forearm_L");
		Require(!rig.FindNodeName(Bone::LeftHand), "Ambiguous hand must stay unassigned");
		Expect(rig, Bone::RightHand, "Hand_R");
		Expect(rig, Bone::RightThumbDistal, "Thumb3_R");
		Expect(rig, Bone::RightIndexIntermediate, "Index_2_R");
		Expect(rig, Bone::LeftFoot, "LeftAnkle");
		Expect(rig, Bone::RightFoot, "RightAnkle");
	}

	/** @brief 手動割り当ての変更、保存形式、再読み込み、壊れた表を読んだ後の状態を確認する */
	void TestFiles(const fs::path& directory, HumanoidRig rig)
	{
		const std::string path = HumanoidRig::MakeFilePath((directory / "example.mesh.fbx").string());
		Require(fs::path(path) == directory / "example.mesh.rig.json", "Sidecar path");
		rig.ClearNodeName(Bone::LeftHand);
		rig.SetNodeName(Bone::Head, "custom_head");
		Require(rig.Save(path), "Save rig");
		const nlohmann::json saved = nlohmann::json::parse(std::ifstream(path));
		Require(saved.at("Version") == 1 && saved.at("Bones").size() == rig.GetAssignments().size(),
			"Version and assigned roles");
		HumanoidRig read;
		Require(read.Load(path), "Load saved rig");
		Require(read.GetAssignments() == rig.GetAssignments(), "Edited rig including the finger roles must round trip");
		read.SetNodeName(Bone::Head, "edited");
		Require(read.Save(path) && rig.Load(path), "Replace existing rig");
		Expect(rig, Bone::Head, "edited");
		for (const char* invalid : {
			R"({"Version":2,"Bones":[]})", R"({"Version":1,"Bones":[{"Role":51,"NodeName":"x"}]})",
			R"({"Version":1,"Bones":[{"Role":4,"NodeName":"a"},{"Role":4,"NodeName":"b"}]})", "{"})
		{
			std::ofstream(path) << invalid;
			Require(!rig.Load(path), "Reject invalid rig");
			Expect(rig, Bone::Head, "edited");
		}
	}
	/**
	 * @brief 敵、プレイヤー、女性の保存済みボーンマッピングを Renderer と Animator の接続を通して確かめる
	 * @param wardenGuess Warden のモデルを調べて得たボーンマッピング
	 * @param captiveGuess Captive のモデルを調べて得たボーンマッピング
	 * @details
	 * - 敵とプレイヤーを切り替え、保存済みの割り当てを推測結果と比較する
	 * - 女性に切り替え、脚の6関節をモデルのノード番号に変換できることを確かめる
	 */
	void TestPublishedModels(const HumanoidRig& wardenGuess, const HumanoidRig& captiveGuess)
	{
		AssetRegistry::GetInstance().Init(fs::absolute("assets"));
		GameObject character;
		Animator* animator = character.AddComponent<Animator>();
		SkeletalMeshRenderer* renderer = character.AddComponent<SkeletalMeshRenderer>(0, "Warden_Mesh");
		const std::shared_ptr<const HumanoidRig> warden = animator->GetHumanoidRig();
		Require(warden && warden->GetAssignments() == wardenGuess.GetAssignments(), "Warden Animator rig");
		Expect(*warden, Bone::LeftLowerArmTwist, "forearm_twist.L");
		Expect(*warden, Bone::RightLowerArmTwist, "forearm_twist.R");

		// モデルを変えると、Animator が同じ接続先から新しいモデルの保存済み割り当てを読むことを確かめる。
		renderer->SetModel("Captive_Mesh");
		const std::shared_ptr<const HumanoidRig> captive = animator->GetHumanoidRig();
		Require(captive && captive->GetAssignments() == captiveGuess.GetAssignments(), "Captive Animator rig after model swap");
		Require(!captive->FindNodeName(Bone::LeftLowerArmTwist) && !captive->FindNodeName(Bone::RightLowerArmTwist),
			"Captive twist roles stay unassigned");
		Expect(*warden, Bone::Head, "head");
		renderer->SetModel("CivilianWoman_Mesh");
		const std::shared_ptr<const HumanoidRig> woman = animator->GetHumanoidRig();
		const SkeletalMesh* mesh = renderer->GetMesh();
		Require(woman && mesh && woman->GetAssignments() == HumanoidRig::Guess(*mesh).GetAssignments(), "Woman Animator rig");
		for (const HumanBone role : {Bone::LeftUpperLeg, Bone::LeftLowerLeg, Bone::LeftFoot,
			Bone::RightUpperLeg, Bone::RightLowerLeg, Bone::RightFoot})
		{
			Require(warden->FindNodeName(role) && captive->FindNodeName(role)
				&& woman->FindNodeIndex(*mesh, role) >= 0, "Leg mapping across models");
		}
		HumanoidRig draft = *woman;
		draft.ClearNodeName(Bone::RightFoot);
		Require(draft.FindNodeIndex(*mesh, Bone::RightFoot) == -1, "Missing foot assignment");
	}

	/**
	 * @brief 実際の Inspector 描画関数が、ボーンの役割とモデルの候補を表示することを確かめる
	 * @param renderer モデルの Inspector を描くコンポーネント
	 * @param logPath ImGui が画面に出したテキストを記録する一時ファイル
	 * @return Inspector が出力したテキスト
	 * @details テスト専用の ImGui コンテキストでボーンの役割欄を開き、描画した文字列を読む。
	 */
	std::string CaptureRigInspector(SkeletalMeshRenderer& renderer, const fs::path& logPath)
	{
		// GUI バックエンドがなくても Inspector の各欄を描けるよう、テスト用のフォントと画面サイズを用意する。
		ImGuiContext* previousContext = ImGui::GetCurrentContext();
		ImGuiContext* testContext = ImGui::CreateContext();
		ImGui::SetCurrentContext(testContext);
		ImGuiIO& io = ImGui::GetIO();
		io.IniFilename = nullptr;
		io.DisplaySize = ImVec2(1024, 1200);
		unsigned char* pixels = nullptr;
		int width = 0;
		int height = 0;
		io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);

		ImGui::NewFrame();
		ImGui::SetNextWindowSize(ImVec2(700, 1100));
		ImGui::Begin("Humanoid Rig Inspector");
		ImGui::GetStateStorage()->SetInt(ImGui::GetID("ボーンの役割"), 1);
		ImGui::LogToFile(0, logPath.string().c_str());
		renderer.DebugComponent();
		ImGui::LogFinish();
		ImGui::End();
		ImGui::Render();
		ImGui::DestroyContext(testContext);
		ImGui::SetCurrentContext(previousContext);

		std::ifstream log(logPath);
		const std::string contents{std::istreambuf_iterator<char>(log), std::istreambuf_iterator<char>()};
		log.close();
		fs::remove(logPath);
		return contents;
	}

	/**
	 * @brief Inspector の保存経路で、割り当ての検証・保存・全 Animator への反映を確かめる
	 * @param directory 配布アセットの代わりに使う一時モデルとボーンマッピングの置き場所
	 * @details
	 * - ボーンマッピングファイルのないモデルに2体の Animator を接続し、推測結果がゲームに公開されないことを確かめる。
	 * - 書き込みに失敗した際は共有値を保持し、保存成功後は両方の Animator が新しい表を読むことを確かめる。
	 * - 不正なファイルと、個別のノード名が見つからないファイルの状態を区別できることを確かめる。
	 */
	void TestModelRigSave(const fs::path& directory)
	{
		const std::filesystem::path fixtureModelDir = directory / "Mesh";
		fs::create_directory(fixtureModelDir);
		fs::create_directory(directory / "Animation");
		const fs::path original = "assets/Mesh/Player/Captive/Captive_Mesh.fbx";
		const std::filesystem::path fixtureAlbedo = fixtureModelDir / "Captive_Albedo.png";
		fs::copy_file(original.parent_path() / fixtureAlbedo.filename(), fixtureAlbedo);
		fs::create_directory(directory / "Image");
		fs::create_directory(directory / "Sound");
		const std::filesystem::path model = fixtureModelDir / "D2Fixture.fbx";
		const std::filesystem::path badModel = fixtureModelDir / "D2CorruptRig.fbx";
		const std::filesystem::path unresolvedModel = fixtureModelDir / "D2UnresolvedRig.fbx";
		for (const std::filesystem::path& path : {model, badModel, unresolvedModel}) fs::copy_file(original, path);

		const std::string badPath = HumanoidRig::MakeFilePath(badModel.generic_string());
		std::ofstream(badPath) << "{";
		const std::string unresolvedPath = HumanoidRig::MakeFilePath(unresolvedModel.generic_string());
		std::ofstream(unresolvedPath) <<
			R"({"Version":1,"Bones":[{"Role":3,"NodeName":"Neck"},{"Role":4,"NodeName":"ObsoleteHead"}]})";

		AssetRegistry::GetInstance().Init(directory);
		GameObject first;
		Animator* firstAnimator = first.AddComponent<Animator>();
		SkeletalMeshRenderer* renderer = first.AddComponent<SkeletalMeshRenderer>(0, "D2Fixture");
		GameObject second;
		Animator* secondAnimator = second.AddComponent<Animator>();
		second.AddComponent<SkeletalMeshRenderer>(0, "D2Fixture");
		const std::string path = AssetRegistry::GetInstance().GetModelPath("D2Fixture");
		const std::shared_ptr<SkeletalMesh> mesh = ResourceManager::LoadSkeletalMesh(path, fixtureModelDir.generic_string());
		Require(mesh && mesh.get() == renderer->GetMesh(), "Renderer shares the cached model");
		const std::shared_ptr<const HumanoidRigAsset> initial = mesh->GetHumanoidRigAsset();
		Require(initial && initial->status == HumanoidRigFileStatus::Missing, "Unsaved rig candidate status");
		Expect(*initial->rig, Bone::Head, "Head");
		Require(!firstAnimator->GetHumanoidRig() && !secondAnimator->GetHumanoidRig(), "Unsaved rig stays in Inspector");
		const std::filesystem::path inspectorLogPath = directory / "rig-inspector.log";
		const std::string preview = CaptureRigInspector(*renderer, inspectorLogPath);
		Require(preview.find("推測した候補") != std::string::npos && preview.find("左前腕") != std::string::npos &&
			preview.find("Forearm.L") != std::string::npos &&
			preview.find("RightFoot") != std::string::npos && preview.find("LeftUpperLeg") != std::string::npos &&
			preview.find("LeftThumbProximal") != std::string::npos && preview.find("Thumb.L") != std::string::npos,
			"Inspector displays unsaved guesses and body and finger role choices");
		Require(!fs::exists(initial->filePath), "Loading and displaying guesses never creates a file");

		HumanoidRig draft = *initial->rig;
		draft.SetNodeName(Bone::Head, "MissingHead");
		Require(!ResourceManager::SaveHumanoidRig(*mesh, draft), "Reject an unresolved node before saving");
		Require(mesh->GetHumanoidRigAsset() == initial && !fs::exists(initial->filePath), "Invalid edit preserves the file and asset");
		draft.ClearNodeName(Bone::Head);

		// 保存先をディレクトリにしてファイルの差し替えを失敗させ、ゲームに編集途中の表が渡らないことを確かめる。
		fs::create_directory(initial->filePath);
		Require(!ResourceManager::SaveHumanoidRig(*mesh, draft), "Reject replacing a directory with a rig file");
		Require(mesh->GetHumanoidRigAsset() == initial && !firstAnimator->GetHumanoidRig(), "Failed write preserves the shared data");
		fs::remove(initial->filePath);
		Require(ResourceManager::SaveHumanoidRig(*mesh, draft), "Save the edited rig");
		const std::shared_ptr<const HumanoidRig> saved = firstAnimator->GetHumanoidRig();
		Require(saved && saved == secondAnimator->GetHumanoidRig(), "Both Animators observe the saved snapshot");
		Require(!saved->FindNodeName(Bone::Head), "Cleared role stays unassigned");
		Expect(*initial->rig, Bone::Head, "Head");
		HumanoidRig reloaded;
		Require(reloaded.Load(initial->filePath) && reloaded.GetAssignments() == saved->GetAssignments(), "Saved file matches the published snapshot");

		// ファイル全体が読めない場合と、一部の役割の名前がモデルから引けない場合を分けて確認する。
		renderer->SetModel("D2CorruptRig");
		const std::shared_ptr<const HumanoidRigAsset> corrupt = renderer->GetMesh()->GetHumanoidRigAsset();
		Require(corrupt->status == HumanoidRigFileStatus::Failed && !firstAnimator->GetHumanoidRig(), "Corrupt rig is distinct from missing");
		Expect(*corrupt->rig, Bone::Head, "Head");
		Require(CaptureRigInspector(*renderer, inspectorLogPath).find("ボーンマッピングの読み込みに失敗しました") != std::string::npos,
			"Inspector distinguishes failed rig files from unsaved guesses");
		renderer->SetModel("D2UnresolvedRig");
		const std::shared_ptr<const HumanoidRigAsset> unresolved = renderer->GetMesh()->GetHumanoidRigAsset();
		Require(unresolved->status == HumanoidRigFileStatus::Loaded &&
			unresolved->unresolvedNodes.at(Bone::Head) == "ObsoleteHead", "Inspector can identify the unresolved role");
		const std::shared_ptr<const HumanoidRig> usable = firstAnimator->GetHumanoidRig();
		Require(usable && !usable->FindNodeName(Bone::Head), "Unresolved node must not reach Animator");
		Expect(*usable, Bone::Neck, "Neck");
		Require(CaptureRigInspector(*renderer, inspectorLogPath).find("頭 に記録されたノードをモデル内で特定できません") != std::string::npos,
			"Inspector identifies which saved role references a missing node");

		for (const std::filesystem::path& file : {model, badModel, unresolvedModel, fs::path(initial->filePath), fs::path(badPath), fs::path(unresolvedPath)})
			fs::remove(file);
		fs::remove(fixtureAlbedo);
		fs::remove(fixtureModelDir);
		fs::remove(directory / "Animation");
		fs::remove(directory / "Image");
		fs::remove(directory / "Sound");
	}
}

/** @brief 配布モデルのボーンの推測、ボーンマッピングの保存、Animator への受け渡しを確かめる */
int main()
{
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization");
		const HumanoidRig warden = GuessFile("assets/Mesh/Enemy/Warden/Warden_Mesh.fbx");
		CheckModel(warden, {"pelvis","spine","chest","neck","head",
			"clavicle.L","upper_arm.L","forearm.L","forearm_twist.L","hand.L",
			"clavicle.R","upper_arm.R","forearm.R","forearm_twist.R","hand.R"});
		const HumanoidRig captive = GuessFile("assets/Mesh/Player/Captive/Captive_Mesh.fbx");
		CheckModel(captive, {"Pelvis","Spine","Chest","Neck","Head",
			"Clavicle.L","UpperArm.L","Forearm.L","","Hand.L",
			"Clavicle.R","UpperArm.R","Forearm.R","","Hand.R",
			"Thumb.L","Thumb2.L","Thumb3.L",
			"Index.L","Index2.L","Index3.L",
			"Middle.L","Middle2.L","Middle3.L",
			"Ring.L","Ring2.L","Ring3.L",
			"Pinky.L","Pinky2.L","Pinky3.L",
			"Thumb.R","Thumb2.R","Thumb3.R",
			"Index.R","Index2.R","Index3.R",
			"Middle.R","Middle2.R","Middle3.R",
			"Ring.R","Ring2.R","Ring3.R",
			"Pinky.R","Pinky2.R","Pinky3.R"});
		const std::filesystem::path directory = fs::temp_directory_path() / ("HumanoidRigTests-" + std::to_string(GetCurrentProcessId()));
		fs::create_directories(directory);
		TestBranches(directory);
		TestFiles(directory, captive);
		TestPublishedModels(warden, captive);
		TestModelRigSave(directory);
		fs::remove(directory / "branches.x");
		fs::remove(directory / "example.mesh.rig.json");
		fs::remove(directory);
		std::cout << "PASS: rig inference, Warden and Captive assets, save failures and shared Animator snapshots" << std::endl;
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << "FAIL: " << error.what() << std::endl;
		return 1;
	}
}
