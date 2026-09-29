#pragma once

#include <SimpleMath.h>
#include <cstdint>
#include <nlohmann/json.hpp>


class VHS
{
public:
    /**
     * @brief VHSフィルターの設定値
     */
    struct alignas(16) VHSSettings
    {
        std::uint32_t enabled = 1;

        float distortion = 0.005f;      // 横方向の映像揺れ
        float chromaticOffset = 0.002f; // RGBのずれ
        float noiseIntensity = 0.03f;   // ノイズ強度

        float scanlineIntensity = 0.08f; // 横線の強さ
        float scanlineFrequency = 600.0f; // 画面縦方向に並べる走査線の密度
        float time = 0.0f;                // シェーダー内の映像揺れを進める経過時間

        float padding = 0.0f; // C++とHLSLの定数バッファを同じ16バイト配置にそろえる
    };

    VHS() = default;
    ~VHS() = default;

    const VHSSettings& GetSetting() const { return mSettings; }

    /**
     * @brief JSONからVHSフィルターの設定を復元する
     * @param root ポストプロセス設定のJSON
     */
    void LoadSetting(const nlohmann::json& root);

    /**
     * @brief VHSフィルターの設定をJSONへ保存する
     * @param root 保存先のポストプロセス設定JSON
     */
    void SaveSetting(nlohmann::json& root) const;

    /**
     * @brief ImGuiからVHSフィルターの設定を編集する
     */
    void DrawImGui();

    /**
     * @brief VHSフィルターの設定を初期値へ戻す
     */
    void Reset();


private:
    VHSSettings mSettings;
};

