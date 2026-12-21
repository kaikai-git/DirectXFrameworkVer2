#include "ParticleEffectLibrary.h"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <iostream>

ParticleEffectLibrary& ParticleEffectLibrary::GetInstance()
{
	static ParticleEffectLibrary instance;
	return instance;
}

std::shared_ptr<ParticleEffect> ParticleEffectLibrary::Get(const std::string& name)
{
	if (!IsValidName(name))
	{
		return nullptr;
	}

	std::lock_guard<std::mutex> lock(mMutex);
	auto found = mEffects.find(name);
	if (found != mEffects.end())
	{
		return found->second;
	}

	auto effect = std::make_shared<ParticleEffect>();
	// ファイルが無い名前でも既定値で使い始められるようにし、Inspectorで調整してから保存できるようにする。
	if (!LoadFileLocked(name, *effect) && std::filesystem::exists(GetPathLocked(name)))
	{
		std::cerr << "ParticleEffectLibrary: failed to read '" << name << "'. Using default values." << std::endl;
	}
	mEffects.emplace(name, effect);
	return effect;
}

bool ParticleEffectLibrary::Save(const std::string& name)
{
	std::lock_guard<std::mutex> lock(mMutex);
	auto found = mEffects.find(name);
	if (found == mEffects.end())
	{
		return false;
	}
	return SaveFileLocked(name, *found->second);
}

bool ParticleEffectLibrary::SaveAs(const std::string& sourceName, const std::string& newName)
{
	if (!IsValidName(newName))
	{
		return false;
	}

	std::lock_guard<std::mutex> lock(mMutex);
	auto source = mEffects.find(sourceName);
	if (source == mEffects.end())
	{
		return false;
	}
	// 元の設定と同じインスタンスを登録すると、片方の編集がもう片方にも反映されてしまうため複製する。
	auto copied = std::make_shared<ParticleEffect>(*source->second);
	if (!SaveFileLocked(newName, *copied))
	{
		return false;
	}

	auto existing = mEffects.find(newName);
	if (existing != mEffects.end())
	{
		// 既に誰かが使っている名前へ上書き保存した場合も、取得済みの参照元が新しい値を見るよう中身を書き換える。
		*existing->second = *copied;
	}
	else
	{
		mEffects.emplace(newName, copied);
	}
	return true;
}

bool ParticleEffectLibrary::Reload(const std::string& name)
{
	std::lock_guard<std::mutex> lock(mMutex);
	auto found = mEffects.find(name);
	if (found == mEffects.end())
	{
		return false;
	}
	// 途中で読み込みに失敗しても編集中の値を壊さないよう、別の領域へ読み込んでから入れ替える。
	ParticleEffect loaded;
	if (!LoadFileLocked(name, loaded))
	{
		return false;
	}
	*found->second = loaded;
	return true;
}

std::vector<std::string> ParticleEffectLibrary::GetEffectNames() const
{
	std::vector<std::string> names;
	std::lock_guard<std::mutex> lock(mMutex);
	std::error_code errorCode;
	for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(mDirectory, errorCode))
	{
		if (!entry.is_regular_file() || entry.path().extension() != ".json")
		{
			continue;
		}
		const std::string name = entry.path().stem().string();
		if (IsValidName(name))
		{
			names.push_back(name);
		}
	}
	std::sort(names.begin(), names.end());
	return names;
}

void ParticleEffectLibrary::SetDirectory(const std::filesystem::path& directory)
{
	std::lock_guard<std::mutex> lock(mMutex);
	mDirectory = directory;
	mEffects.clear();
}

std::filesystem::path ParticleEffectLibrary::GetDirectory() const
{
	std::lock_guard<std::mutex> lock(mMutex);
	return mDirectory;
}

bool ParticleEffectLibrary::IsValidName(const std::string& name)
{
	if (name.empty())
	{
		return false;
	}
	return std::all_of(name.begin(), name.end(), [](char character)
	{
		const unsigned char code = static_cast<unsigned char>(character);
		return std::isalnum(code) || character == '_' || character == '-';
	});
}

std::filesystem::path ParticleEffectLibrary::GetPathLocked(const std::string& name) const
{
	return mDirectory / (name + ".json");
}

bool ParticleEffectLibrary::LoadFileLocked(const std::string& name, ParticleEffect& effect) const
{
	std::ifstream file(GetPathLocked(name));
	if (!file)
	{
		return false;
	}
	// 手で編集したJSONの書き間違いでゲームを止めないよう、例外を出さずに読み込み失敗として扱う。
	const nlohmann::json json = nlohmann::json::parse(file, nullptr, false);
	if (json.is_discarded() || !json.is_object())
	{
		return false;
	}
	effect.Load(json);
	return true;
}

bool ParticleEffectLibrary::SaveFileLocked(const std::string& name, const ParticleEffect& effect) const
{
	std::error_code errorCode;
	std::filesystem::create_directories(mDirectory, errorCode);
	if (errorCode)
	{
		std::cerr << "ParticleEffectLibrary: failed to create '" << mDirectory.string() << "': " << errorCode.message() << std::endl;
		return false;
	}

	std::ofstream file(GetPathLocked(name));
	if (!file)
	{
		std::cerr << "ParticleEffectLibrary: failed to write '" << name << "'." << std::endl;
		return false;
	}
	file << effect.Save().dump(4);
	return static_cast<bool>(file);
}
