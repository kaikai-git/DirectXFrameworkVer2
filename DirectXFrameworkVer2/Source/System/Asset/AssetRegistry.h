#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <vector>

class AssetRegistry
{
public:
    static AssetRegistry& GetInstance();

    void Initialize(const std::filesystem::path& assetRoot = "assets");

    const std::map<std::string, std::string>& GetModelMap() const;
    const std::map<std::string, std::string>& GetSpriteMap() const;
    const std::map<std::string, std::string>& GetSoundMap() const;

    std::string GetModelPath(const std::string& name) const;
    std::string GetSpritePath(const std::string& name) const;
    std::string GetSoundPath(const std::string& name) const;

private:
    AssetRegistry() = default;
    void ScanModelDirectory( const std::filesystem::path& directory);   //Modelフォルダ内からファイルを登録
    void ScanSpriteDirectory(const std::filesystem::path& directory);    //Imageフォルダ内からファイルを登録
    void ScanSoundDirectory(const std::filesystem::path& directory);    //Soundフォルダ内からファイルを登録
    void RegisterModel(const std::filesystem::path& path);
    void RegisterSprite(const std::filesystem::path& path);
    void RegisterSound(const std::filesystem::path& path);

private:
    std::map<std::string, std::string> modelMap;    /**/
    std::map<std::string, std::string> spriteMap;
    std::map<std::string, std::string> soundMap;
};
