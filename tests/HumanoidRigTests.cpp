#include "System/Animation/HumanoidRig.h"
#include "Renderer.h"
#include "SkeletalMesh.h"
#include "TestSupport.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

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
		const auto* actual = rig.FindNodeName(role);
		Require(actual && *actual == name, "Expected bone: " + name);
	}

	/** @brief 左右とねじれ骨を含め、配布モデルの全役割を照合する */
	void CheckModel(const HumanoidRig& rig, const std::vector<std::string>& names)
	{
		for (size_t i = 0; i < names.size(); ++i)
		{
			const Bone role = static_cast<Bone>(i);
			if (names[i].empty()) Require(!rig.FindNodeName(role), "Unexpected twist assignment");
			else Expect(rig, role, names[i]);
		}
	}

	/** @brief 左右の表記が混在し、別の枝にも前腕の候補があるモデルで曖昧さを確認する */
	void TestBranches(const fs::path& directory)
	{
		const auto path = directory / "branches.x";
		std::ofstream(path) << R"(xof 0303txt 0032
Frame Root {
 Frame LeftUpperArm {
  Frame Forearm_L {
   Frame LeftHand {}
   Frame Wrist_L {}
  }
 }
 Frame UpperArm_R {
  Frame LeftForearm {}
  Frame RightForearm { Frame Hand_R {} }
 }
 Mesh Triangle {
  3;0;0;0;,1;0;0;,0;1;0;;
  1;3;0,1,2;;
 }
}
)";
		const auto rig = GuessFile(path);
		Expect(rig, Bone::LeftUpperArm, "LeftUpperArm");
		Expect(rig, Bone::LeftLowerArm, "Forearm_L");
		Require(!rig.FindNodeName(Bone::LeftHand), "Ambiguous hand must stay unassigned");
		Expect(rig, Bone::RightHand, "Hand_R");
	}

	/** @brief 手動割り当ての変更、保存形式、再読み込み、壊れた表を読んだ後の状態を確認する */
	void TestFiles(const fs::path& directory, HumanoidRig rig)
	{
		const auto path = HumanoidRig::MakeFilePath((directory / "example.mesh.fbx").string());
		Require(fs::path(path) == directory / "example.mesh.rig.json", "Sidecar path");
		rig.ClearNodeName(Bone::LeftHand);
		rig.SetNodeName(Bone::Head, "custom_head");
		Require(rig.Save(path), "Save rig");
		const auto saved = nlohmann::json::parse(std::ifstream(path));
		Require(saved.at("Version") == 1 && saved.at("Bones").size() == 14, "Version and assigned roles");
		HumanoidRig read;
		Require(read.Load(path), "Load saved rig");
		for (int i = 0; i <= static_cast<int>(Bone::RightHand); ++i)
		{
			const Bone role = static_cast<Bone>(i);
			if (role == Bone::LeftHand) Require(!read.FindNodeName(role), "Cleared hand must stay absent");
			else Expect(read, role, *rig.FindNodeName(role));
		}
		read.SetNodeName(Bone::Head, "edited");
		Require(read.Save(path) && rig.Load(path), "Replace existing rig");
		Expect(rig, Bone::Head, "edited");
		for (const char* invalid : {
			R"({"Version":2,"Bones":[]})", R"({"Version":1,"Bones":[{"Role":15,"NodeName":"x"}]})",
			R"({"Version":1,"Bones":[{"Role":4,"NodeName":"a"},{"Role":4,"NodeName":"b"}]})", "{"})
		{
			std::ofstream(path) << invalid;
			Require(!rig.Load(path), "Reject invalid rig");
			Expect(rig, Bone::Head, "edited");
		}
	}
}

/** @brief 配布モデルと意図的に曖昧にした骨階層で、対応表の推測と永続化を確かめる */
int main()
{
	try
	{
		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization");
		const auto warden = GuessFile("assets/Model/Enemy/Warden_v26/Warden_Mesh_v30.fbx");
		CheckModel(warden, {"pelvis","spine","chest","neck","head",
			"clavicle.L","upper_arm.L","forearm.L","forearm_twist.L","hand.L",
			"clavicle.R","upper_arm.R","forearm.R","forearm_twist.R","hand.R"});
		const auto captive = GuessFile("assets/Model/Player/Captive_v01/Captive_Mesh_v01.fbx");
		CheckModel(captive, {"Pelvis","Spine","Chest","Neck","Head",
			"Clavicle.L","UpperArm.L","Forearm.L","","Hand.L",
			"Clavicle.R","UpperArm.R","Forearm.R","","Hand.R"});
		const auto directory = fs::temp_directory_path() / ("HumanoidRigTests-" + std::to_string(GetCurrentProcessId()));
		fs::create_directories(directory);
		TestBranches(directory);
		TestFiles(directory, warden);
		fs::remove(directory / "branches.x");
		fs::remove(directory / "example.mesh.rig.json");
		fs::remove(directory);
		std::cout << "PASS: Warden, Captive, branch and ambiguity checks, rig JSON" << std::endl;
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << "FAIL: " << error.what() << std::endl;
		return 1;
	}
}
