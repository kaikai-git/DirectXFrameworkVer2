#include "AssetRegistry.h"

#include <algorithm>
#include <cctype>
#include <initializer_list>
#include <iostream>

/** @brief フォルダからアセットを集め、種類ごとのキーに割り当てる処理をまとめる */
namespace
{
    using AssetPathMap = std::map<std::string, std::string>;

    /**
     * @brief マップにアセットのパスを登録する
     * @param assets 登録先のマップ
     * @param assetLabel 重複時のログに表示するアセットの種類
     * @param key 拡張子を除いたファイル名
     * @param path 登録するアセットのパス
     * @details
     * - キーが未登録なら、ファイルパスを登録する
     * - 重複なら先に登録したファイルを使い、両方のパスを警告に出す
     */
    void RegisterAsset(AssetPathMap& assets, const char* assetLabel,
        const std::string& key, const std::string& path)
    {
        const auto [existing, inserted] = assets.try_emplace(key, path);
        if (!inserted)
        {
            std::cerr << "Duplicate " << assetLabel << " asset name: " << key
                << " (using " << existing->second << ", ignoring " << path << ")\n";
        }
    }

    /**
     * @brief フォルダ以下を再帰的に調べ、対応する拡張子のファイルをマップへ登録する
     * @param directory 走査するフォルダ
     * @param assetLabel 重複時のログに表示するアセットの種類
     * @param extensions 登録する拡張子。小文字で指定する
     * @param assets 登録先のマップ
     * @details
     * - フォルダが無ければ、対象のパスを警告に出して走査を終了する
     * - サブフォルダをたどり、対応する拡張子の通常ファイルだけを登録する
     */
    void ScanAssetDirectory(
        const std::filesystem::path& directory,
        const char* assetLabel,
        std::initializer_list<const char*> extensions,
        AssetPathMap& assets)
    {
        if (!std::filesystem::is_directory(directory))
        {
            std::cerr << "Asset directory does not exist: " << directory.generic_string() << '\n';
            return;
        }

        for (const auto& entry : std::filesystem::recursive_directory_iterator(directory))
        {
            if (!entry.is_regular_file())
            {
                continue;
            }

            const std::filesystem::path& path = entry.path();
            const std::string extension = AssetRegistry::GetLowerCaseExtension(path);

            const bool isSupported = std::any_of(
                extensions.begin(),
                extensions.end(),
                [&extension](const char* supported)
                {
                    return extension == supported;
                });

            if (isSupported)
            {
                RegisterAsset(assets, assetLabel, path.stem().string(), path.generic_string());
            }
        }
    }

    /**
     * @brief 指定された名前に対応するファイルパスを取得する
     * @param assets 検索するマップ
     * @param name 取得するアセットのキー
     * @return ファイルのパス。見つからなかった場合は空文字列
     */
    std::string FindAssetPath(const AssetPathMap& assets, const std::string& name)
    {
        const auto iterator = assets.find(name);

        if (iterator == assets.end())
        {
            return {};
        }

        return iterator->second;
    }
}

AssetRegistry& AssetRegistry::GetInstance()
{
    static AssetRegistry instance;
    return instance;
}

/**
 * @details
 * - 既存の一覧を消し、アセットルートが無ければ空のまま終了する
 * - Meshをモデル、Animationをクリップの一覧へ登録する
 * - スプライトと音源をそれぞれのフォルダから登録する
 */
void AssetRegistry::Init(const std::filesystem::path& assetRoot)
{
    mModelMap.clear();
    mAnimationMap.clear();
    mSpriteMap.clear();
    mSoundMap.clear();

    if (!std::filesystem::exists(assetRoot))
    {
        std::cerr
            << "Asset directory does not exist: "
            << assetRoot.string()
            << std::endl;

        return;
    }

    ScanAssetDirectory(assetRoot / "Mesh", "model", { ".obj", ".fbx", ".x" }, mModelMap);
    // OBJはクリップを持たないため、AnimationではFBXとXだけを一覧に登録する。
    ScanAssetDirectory(assetRoot / "Animation", "animation", { ".fbx", ".x" }, mAnimationMap);
    ScanAssetDirectory(assetRoot / "Image", "sprite", { ".png", ".jpg", ".jpeg", ".dds" }, mSpriteMap);
    // MP3はXAudio2へ渡す前にMedia FoundationでPCMへ変換するため、WAVと同様に登録する。
    ScanAssetDirectory(assetRoot / "Sound", "sound", { ".wav", ".mp3" }, mSoundMap);
}

std::string AssetRegistry::GetLowerCaseExtension(const std::filesystem::path& path)
{
    std::string extension = path.extension().string();  //拡張子を取得

    //拡張子を小文字に統一
    std::transform(
        extension.begin(),
        extension.end(),
        extension.begin(),
        [](unsigned char character)
        {
            return static_cast<char>(std::tolower(character));
        });

    return extension;
}

const std::map<std::string, std::string>&
AssetRegistry::GetModelMap() const
{
    return mModelMap;
}

const std::map<std::string, std::string>&
AssetRegistry::GetAnimationMap() const
{
    return mAnimationMap;
}

const std::map<std::string, std::string>&
AssetRegistry::GetSpriteMap() const
{
    return mSpriteMap;
}

const std::map<std::string, std::string>&
AssetRegistry::GetSoundMap() const
{
    return mSoundMap;
}

/**
 * @brief 指定されたモデル名に対応するファイルパスを取得する
 *
 * モデル登録マップから指定された名前を検索し、
 * 登録されている場合はモデルファイルのパスを返す。
 * 見つからなかった場合は空文字列を返す。
 *
 * @param name 取得するモデルのキー
 * @return モデルファイルのパス。見つからなかった場合は空文字列
 */
std::string AssetRegistry::GetModelPath(const std::string& name) const
{
    return FindAssetPath(mModelMap, name);
}

std::string AssetRegistry::GetAnimationPath(const std::string& key) const
{
    return FindAssetPath(mAnimationMap, key);
}

std::string AssetRegistry::GetSpritePath(const std::string& name) const
{
    return FindAssetPath(mSpriteMap, name);
}

std::string AssetRegistry::GetSoundPath(const std::string& name) const
{
    return FindAssetPath(mSoundMap, name);
}


