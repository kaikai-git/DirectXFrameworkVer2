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
     * @param directoryLabel フォルダが無い場合のログに表示する名前
     * @param assetLabel 重複時のログに表示するアセットの種類
     * @param extensions 登録する拡張子。小文字で指定する
     * @param assets 登録先のマップ
     * @param isOptional フォルダがまだ無くても警告を出さない場合はtrue
     * @details
     * - フォルダが無ければ、必須のフォルダだけ警告して走査を終了する
     * - サブフォルダをたどり、対応する拡張子の通常ファイルだけを登録する
     */
    void ScanAssetDirectory(
        const std::filesystem::path& directory,
        const char* directoryLabel,
        const char* assetLabel,
        std::initializer_list<const char*> extensions,
        AssetPathMap& assets,
        bool isOptional = false)
    {
        if (!std::filesystem::is_directory(directory))
        {
            if (!isOptional)
            {
                std::cerr << directoryLabel << " directory does not exist: " << directory.generic_string() << '\n';
            }
            return;
        }

        //指定したフォルダの中にあるすべての子フォルダを再帰的に調べる
        for (const auto& entry : std::filesystem::recursive_directory_iterator(directory))
        {
            // //ファイルか判定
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
 * - Modelを1回走査し、移行前のキーを同じパスで両方の一覧に補う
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

    const auto modelExtensions = { ".obj", ".fbx", ".x" };
    ScanAssetDirectory(assetRoot / "Mesh", "Mesh", "model", modelExtensions, mModelMap, true);
    // OBJはクリップを持たないため、移行先のAnimationではFBXとXだけを一覧に登録する。
    ScanAssetDirectory(assetRoot / "Animation", "Animation", "animation", { ".fbx", ".x" }, mAnimationMap, true);

    // Model内の各キーは従来と同じ走査でパスを決め、重複する旧素材があっても両方の欄で解決先をそろえる。
    AssetPathMap legacyModels;
    ScanAssetDirectory(assetRoot / "Model", "Model", "model", modelExtensions, legacyModels, true);
    for (const auto& [key, path] : legacyModels)
    {
        RegisterAsset(mModelMap, "model", key, path);
        RegisterAsset(mAnimationMap, "animation", key, path);
    }
    ScanAssetDirectory(assetRoot / "Image", "Image", "sprite", { ".png", ".jpg", ".jpeg", ".dds" }, mSpriteMap);
    // MP3はXAudio2へ渡す前にMedia FoundationでPCMへ変換するため、WAVと同様に登録する。
    ScanAssetDirectory(assetRoot / "Sound", "Sound", "sound", { ".wav", ".mp3" }, mSoundMap);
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


