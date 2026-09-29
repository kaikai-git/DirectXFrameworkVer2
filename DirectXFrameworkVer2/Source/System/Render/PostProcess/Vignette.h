#pragma once

#include <SimpleMath.h>
#include <cstdint>
#include <nlohmann/json.hpp>

class Vignette
{
public:

    /**
     * @brief ビネットの設定値
     */
    struct alignas(16) VignetteSettings
    {
        std::uint32_t enabled = 1;
        float intensity = 0.35f;   // 暗くする強さ
        float smoothness = 0.5f;   // 中央→周辺への境界の滑らかさ
        float radius = 0.75f;      // 暗くなり始める範囲
        DirectX::SimpleMath::Vector3 color =
        {
            0.0f,
            0.0f,
            0.0f
        }; // 周辺部へ補間する色。黒なら従来の暗転になる。
    };

public:
    Vignette() = default;
    ~Vignette() = default;

    const VignetteSettings& GetSetting() const { return mSettings; }
    /**
     * @brief JSONから固有設定を復元する。旧形式のルート直下の設定にも対応する
     * @param root ポストプロセス設定のJSON
     */
    void LoadSetting(const nlohmann::json& root);

    /**
     * @brief 全体のEnabledを変更せず、固有設定をJSONへ保存する
     * @param root 保存先のポストプロセス設定JSON
     */
    void SaveSetting(nlohmann::json& root) const;

    ///** @brief GPUリソースを操作せず、編集用設定から転送用データを組み立てる */
    //ConstantBufferData BuildConstantBufferData() const;
    /** @brief 設定をメモリ上で編集し、描画へ即時反映できるようにする */
    void DrawImGui();

    /** @brief ビネット固有設定だけを初期値へ戻す */
    void Reset();


private:
    VignetteSettings mSettings;
};
