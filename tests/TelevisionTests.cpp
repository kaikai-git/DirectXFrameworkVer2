#include "Component/Gimmick/Television.h"
#include "Component/Gimmick/TelevisionScreenRenderer.h"
#include "Component/Player/PlayerDetector.h"
#include "CameraComponent.h"
#include "ComponentFactory.h"
#include "Asset/AssetRegistry.h"
#include "SceneManager.h"
#include "Prefab/PrefabUtility.h"
#include "SoundDataBase.h"
#include "SoundManager.h"
#include "Transform.h"
#include "TestSupport.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <cstring>
#include <limits>
#include "RuntimeTestSupport.h"

/**
 * @brief モデルを読み込まないテストシーンへ実際のSEだけを用意し、ループ再生を検証可能にする
 * @param projectDir 実アセットのあるプロジェクトディレクトリ
 * @param fixture テストシーンの一時ディレクトリ
 */
static void PrepareSoundFixture(const std::filesystem::path& projectDir, const std::filesystem::path& fixture)
{
	const auto assets = fixture / "assets";
	std::filesystem::create_directories(assets / "Mesh");
	std::filesystem::create_directories(assets / "Animation");
	std::filesystem::create_directories(assets / "Image");
	const auto soundSource = projectDir / "assets/Sound";
	for (const auto& entry : std::filesystem::recursive_directory_iterator(soundSource))
	{
		if (entry.is_regular_file())
		{
			const auto destination = assets / "Sound" / std::filesystem::relative(entry.path(), soundSource);
			std::filesystem::create_directories(destination.parent_path());
			std::filesystem::copy_file(entry.path(), destination,
				std::filesystem::copy_options::overwrite_existing);
		}
	}
	AssetRegistry::GetInstance().Init(assets);
	SoundDataBase::GetInstance().Init(projectDir / "assets/Sound/SoundDatabase.json");
	const SoundData& tvSound = SoundDataBase::GetInstance().GetDefinition(SELabel::TV);
	Require(tvSound.assetKey == "SE_TV" && tvSound.loop, "TV sound must use looping SE_TV");
}

/**
 * @brief 実際の砂嵐シェーダーをWARPで描き、時間変化・停止・明るさをピクセルで検証する
 * @param projectDir シェーダーが存在するプロジェクトディレクトリ
 * @param outputDir 検証画像の保存先
 */
static void CheckShader(const std::filesystem::path& projectDir, const std::filesystem::path& outputDir)
{
	using Microsoft::WRL::ComPtr;
	ComPtr<ID3D11Device> device;
	ComPtr<ID3D11DeviceContext> context;
	Require(SUCCEEDED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0,
		nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, &context)), "WARP device failed");
	ComPtr<ID3DBlob> psCode, vsCode, errors;
	const auto shaderPath = projectDir / "Shader/TelevisionPixelShader.hlsl";
	const HRESULT compiled = D3DCompileFromFile(shaderPath.c_str(), nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE,
		"main", "ps_5_0", D3DCOMPILE_ENABLE_STRICTNESS, 0, &psCode, &errors);
	if (FAILED(compiled) && errors)
	{
		std::cerr << static_cast<const char*>(errors->GetBufferPointer());
	}
	Require(SUCCEEDED(compiled), "Television shader compilation failed");
	const char* vertexSource =
		"struct Out { float4 pos:SV_POSITION; float3 worldPosition:TEXCOORD1;"
		"float3 worldNormal:TEXCOORD2; float4 col:COLOR0; float2 tex:TEXCOORD0; };"
		"Out main(uint id:SV_VertexID) { Out o=(Out)0;"
		"o.tex=float2((id<<1)&2,id&2); o.pos=float4(o.tex*float2(2,-2)+float2(-1,1),0,1);"
		"o.col=1; return o; }";
	Require(SUCCEEDED(D3DCompile(vertexSource, std::strlen(vertexSource), nullptr, nullptr, nullptr,
		"main", "vs_5_0", 0, 0, &vsCode, &errors)), "Test vertex shader failed");
	ComPtr<ID3D11PixelShader> ps;
	ComPtr<ID3D11VertexShader> vs;
	Require(SUCCEEDED(device->CreatePixelShader(psCode->GetBufferPointer(), psCode->GetBufferSize(), nullptr, &ps)), "PS failed");
	Require(SUCCEEDED(device->CreateVertexShader(vsCode->GetBufferPointer(), vsCode->GetBufferSize(), nullptr, &vs)), "VS failed");
	constexpr UINT Width = 320, Height = 240;
	D3D11_TEXTURE2D_DESC desc{};
	desc.Width = Width;
	desc.Height = Height;
	desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
	desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	desc.BindFlags = D3D11_BIND_RENDER_TARGET;
	ComPtr<ID3D11Texture2D> target, staging;
	ComPtr<ID3D11RenderTargetView> rtv;
	Require(SUCCEEDED(device->CreateTexture2D(&desc, nullptr, &target)), "Target failed");
	Require(SUCCEEDED(device->CreateRenderTargetView(target.Get(), nullptr, &rtv)), "RTV failed");
	desc.BindFlags = 0;
	desc.Usage = D3D11_USAGE_STAGING;
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
	Require(SUCCEEDED(device->CreateTexture2D(&desc, nullptr, &staging)), "Readback failed");
	D3D11_BUFFER_DESC bufferDesc{};
	bufferDesc.ByteWidth = 16;
	bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	ComPtr<ID3D11Buffer> constants;
	Require(SUCCEEDED(device->CreateBuffer(&bufferDesc, nullptr, &constants)), "Constants failed");
	D3D11_RASTERIZER_DESC rasterDesc{};
	rasterDesc.FillMode = D3D11_FILL_SOLID;
	rasterDesc.CullMode = D3D11_CULL_NONE;
	rasterDesc.DepthClipEnable = TRUE;
	ComPtr<ID3D11RasterizerState> raster;
	Require(SUCCEEDED(device->CreateRasterizerState(&rasterDesc, &raster)), "Rasterizer failed");
	context->RSSetState(raster.Get());
	const D3D11_VIEWPORT viewport{0, 0, float(Width), float(Height), 0, 1};
	context->RSSetViewports(1, &viewport);
	context->OMSetRenderTargets(1, rtv.GetAddressOf(), nullptr);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	context->VSSetShader(vs.Get(), nullptr, 0);
	context->PSSetShader(ps.Get(), nullptr, 0);
	context->PSSetConstantBuffers(7, 1, constants.GetAddressOf());
	// 同じ描画先を全画面で上書きし、時刻以外の違いが比較へ混ざらないようにする。
	auto draw = [&](float time, float brightness)
	{
		const float values[4] = {time, brightness, 24.0f, 0.0f};
		context->UpdateSubresource(constants.Get(), 0, nullptr, values, 0, 0);
		context->Draw(3, 0);
		context->CopyResource(staging.Get(), target.Get());
		D3D11_MAPPED_SUBRESOURCE mapped{};
		Require(SUCCEEDED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)), "Map failed");
		std::vector<uint32_t> pixels(Width * Height);
		for (UINT y = 0; y < Height; ++y)
		{
			std::memcpy(pixels.data() + y * Width, static_cast<const char*>(mapped.pData) + y * mapped.RowPitch,
				Width * sizeof(uint32_t));
		}
		context->Unmap(staging.Get(), 0);
		return pixels;
	};
	const auto first = draw(0.0f, 0.75f);
	const auto later = draw(0.5f, 0.75f);
	Require(later == draw(0.5f, 0.75f), "Paused time must produce exactly the same pixels");
	size_t changed = 0, lit = 0;
	for (size_t i = 0; i < first.size(); ++i)
	{
		changed += first[i] != later[i];
		lit += (first[i] & 0xffffff) != 0;
	}
	Require(changed > first.size() / 2, "Static must visibly animate");
	Require(lit == first.size(), "Screen must emit without scene lights");
	for (uint32_t pixel : draw(0.0f, 0.0f))
	{
		Require((pixel & 0xffffff) == 0, "Zero brightness must be black");
	}
	for (const auto& entry : {std::make_pair("static_0.ppm", &first), std::make_pair("static_1.ppm", &later)})
	{
		std::ofstream file(outputDir / entry.first, std::ios::binary);
		file << "P6\n" << Width << " " << Height << "\n255\n";
		for (uint32_t pixel : *entry.second)
		{
			const char rgb[3] = {char(pixel & 255), char((pixel >> 8) & 255), char((pixel >> 16) & 255)};
			file.write(rgb, 3);
		}
	}
	std::cout << "PASS: WARP rendered animated static, pause, emission and brightness\n";
}

/**
 * @brief プレハブの参照解決・調べる操作・個体の独立性・Playの復元を実際のエンジンで検証する
 * @return すべて通れば0
 */
int main()
{
	const auto projectDir = std::filesystem::current_path();
	const auto outputDir = projectDir.parent_path() / "x64/TelevisionTests";
	auto& manager = SceneManager::GetInstance();
	try
	{
		const auto fixture = outputDir / "fixture";
		std::filesystem::create_directories(fixture);
		PrepareSoundFixture(projectDir, fixture);
		ComponentFactory::RegisterComponents();
		std::filesystem::current_path(fixture);
		manager.RequestChangeScene(SceneName::Title);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene && manager.IsEditMode(), "Test must begin in Edit");
		std::ifstream file(projectDir / "Json/Prefabs/Television.prefab.json");
		Require(file.is_open(), "Open Television.prefab.json");
		nlohmann::json prefab;
		file >> prefab;
		GameObject* root = PrefabUtility::InstantiatePrefabJson(prefab, "Television");
		GameObject* other = PrefabUtility::InstantiatePrefabJson(prefab, "Television");
		Require(root && other, "TV prefab must instantiate");
		// 保存時の部屋内の座標に左右されず、テスト用カメラの正面に一台だけ置く。
		root->GetTransform()->SetLocalPosition(0.0f, 0.0f, 0.0f);
		other->GetTransform()->SetLocalScale(1.0f, 1.0f, 1.0f);
		root->GetTransform()->SetLocalScale(1.0f, 1.0f, 1.0f);
		other->GetTransform()->SetLocalPosition(10.0f, 0.0f, 0.0f);
		scene->StartEditor();
		auto* tv = root->GetComponent<Television>();
		const auto rootUuid = root->GetUUID();
		const auto screenUuid = tv->SaveComponent().at("ScreenObject").get<std::string>();
		auto* screenObject = scene->FindGameObjectByUUID(screenUuid);
		auto* screen = screenObject ? screenObject->GetComponent<TelevisionScreenRenderer>() : nullptr;
		auto* otherTv = other->GetComponent<Television>();
		auto* otherScreenObject = scene->FindGameObjectByUUID(otherTv->SaveComponent().at("ScreenObject").get<std::string>());
		auto* otherScreen = otherScreenObject->GetComponent<TelevisionScreenRenderer>();
		Require(screen && screenObject->GetParent() == root, "Screen reference and parenting must resolve");
		Require(!tv->IsPoweredOn() && !screen->IsPoweredOn(), "TV must start off");
		Require(screenObject != otherScreenObject, "Instances must not share screen references");
		tv->OnInteracted();
		StepRuntime(screen, 0.5f);
		Require(tv->IsPoweredOn() && screen->IsPoweredOn() && screen->GetAnimationTime() == 0.5f, "On must animate");
		Require(!otherScreen->IsPoweredOn(), "Other TVs must remain off");
		StepRuntime(tv, 0.0f);
		Require(screen->GetAnimationTime() == 0.5f, "State sync must not restart animation each frame");
		screen->UpdateEditor(1.0f);
		Require(screen->GetAnimationTime() == 0.5f, "Editor update must not advance animation");
		tv->OnInteracted();
		StepRuntime(screen, 3.0f);
		Require(!screen->IsPoweredOn() && screen->GetAnimationTime() == 0.0f, "Off must reset and stop animation");
		tv->SetEnabled(false);
		tv->OnInteracted();
		Require(!tv->IsPoweredOn(), "Disabled TV must ignore interaction");
		tv->SetEnabled(true);
		tv->SetPoweredOn(true);
		StepRuntime(screen, std::numeric_limits<float>::quiet_NaN());
		Require(screen->GetAnimationTime() == 0.0f, "Invalid delta must not poison shader time");
		StepRuntime(screen, 61.25f);
		Require(screen->GetAnimationTime() == 1.25f, "Long sessions must retain bounded animation time");
		Require(tv->SaveComponent().at("IsPoweredOn") == true, "Power state must serialize");
		tv->SetPoweredOn(false);

		GameObject* player = GameObject::Instantiate("TVTestPlayer");
		GameObject* camera = GameObject::Instantiate("TVTestCamera");
		camera->GetTransform()->SetParent(player->GetTransform(), false);
		camera->GetTransform()->SetLocalPosition(0.0f, 0.35f, -2.0f);
		camera->AddComponent<CameraComponent>();
		auto* detector = player->AddComponent<PlayerDetector>();
		scene->StartEditor();
		detector->StartRuntime();
		Require(detector->FindInteractableObject() == root, "Player ray must find the television");
		IInteracted* interaction = dynamic_cast<IInteracted*>(tv);
		Require(interaction != nullptr, "TV must implement the existing interact interface");
		interaction->OnInteracted(player);
		Require(screen->IsPoweredOn(), "Player interaction must reach the screen");
		tv->SetPoweredOn(false);
		detector->SetEnabled(false);
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		tv->OnInteracted();
		SoundManager& sound = SoundManager::GetInstance();
		Require(sound.IsSEPlaying(SELabel::TV, root), "Turning on must start TV sound");
		otherTv->OnInteracted();
		Require(sound.IsSEPlaying(SELabel::TV, other), "Each TV must own its loop");
		tv->OnInteracted();
		Require(!sound.IsSEPlaying(SELabel::TV, root) && sound.IsSEPlaying(SELabel::TV, other),
			"Turning off must stop only that TV sound");
		tv->OnInteracted();
		otherTv->OnInteracted();
		Require(sound.IsSEPlaying(SELabel::TV, root) && !sound.IsSEPlaying(SELabel::TV, other),
			"Turning on again must restart one loop");
		StepRuntime(scene, 0.25f);
		const float beforePause = screen->GetAnimationTime();
		Require(beforePause > 0.0f, "Play must advance animation");
		manager.RequestPausePlayMode();
		manager.ApplyPendingChanges();
		scene->UpdateEditor(1.0f);
		Require(manager.IsPaused() && screen->GetAnimationTime() == beforePause, "Pause must freeze animation");
		manager.RequestResumePlayMode();
		manager.ApplyPendingChanges();
		StepRuntime(scene, 0.25f);
		Require(screen->GetAnimationTime() > beforePause, "Resume must continue animation");
		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
		scene = manager.GetCurrentScene();
		scene->StartEditor();
		root = scene->FindGameObjectByUUID(rootUuid);
		screenObject = scene->FindGameObjectByUUID(screenUuid);
		Require(root && screenObject && !root->GetComponent<Television>()->IsPoweredOn() &&
			!screenObject->GetComponent<TelevisionScreenRenderer>()->IsPoweredOn(), "Stop must restore the saved off state");
		// 欠落した参照も保存可能なため、画面を削除した後の操作でクラッシュしないことを確かめる。
		tv = root->GetComponent<Television>();
		tv->LoadComponent({{"ScreenObject", "missing"}, {"IsPoweredOn", false}});
		tv->OnInteracted();
		Require(tv->IsPoweredOn(), "Missing screen must not crash power control");
		manager.Uninit();
		std::filesystem::current_path(projectDir);
		CheckShader(projectDir, outputDir);
		std::cout << "TelevisionTests passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		manager.Uninit();
		std::filesystem::current_path(projectDir);
		std::cerr << "TelevisionTests failed: " << error.what() << '\n';
		return 1;
	}
}
