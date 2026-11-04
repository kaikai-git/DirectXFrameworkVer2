#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <vector>

class AssetRegistry
{
public:
    static AssetRegistry& GetInstance();

    void Init(const std::filesystem::path& assetRoot = "assets");

    const std::map<std::string, std::string>& GetModelMap() const;
    const std::map<std::string, std::string>& GetSpriteMap() const;
    const std::map<std::string, std::string>& GetSoundMap() const;

    std::string GetModelPath(const std::string& name) const;
    std::string GetSpritePath(const std::string& name) const;
    std::string GetSoundPath(const std::string& name) const;

    /**
     * @brief 大文字小文字を区別せずに形式を判定できるよう、拡張子を小文字で取得する
     * @param path 拡張子を取得するファイルのパス
     * @return 先頭のドットを含む小文字の拡張子
     */
    static std::string GetLowerCaseExtension(const std::filesystem::path& path);

private:
    AssetRegistry() = default;

private:
    std::map<std::string, std::string> mModelMap;    /**/
    std::map<std::string, std::string> mSpriteMap;
    std::map<std::string, std::string> mSoundMap;
};
