#pragma once

#include <optional>

/**
 * @brief 垂直同期の有無とフレームレート上限を、ゲームループと描画で共有する
 *
 * フレームレートの上限は、垂直同期（Presentでモニターの画面更新を待つ）と、
 * ゲームループが次のフレームまで待つフレームレート上限の2つで決まる。
 * 既定は垂直同期あり・上限なしで、モニターのリフレッシュレートに合わせて描画する。
 * 最大FPSを測るときは両方を外す。
 */
class FrameRateSettings final
{
public:
    FrameRateSettings() = delete;

    // 市販のゲームの設定画面にある上限の値に合わせ、よく使われるモニターのリフレッシュレートを選択肢にする。
    static constexpr int FrameRateLimitChoices[] = {10, 30, 60, 120, 144, 240 };    ///< 設定画面で選べるフレームレート上限（FPS）

    static bool IsVSyncEnabled() { return sIsVSyncEnabled; }
    static void SetVSyncEnabled(bool isEnabled) { sIsVSyncEnabled = isEnabled; }

    /** @return ゲームループのフレームレート上限（FPS）。上限なしの場合はstd::nullopt */
    static std::optional<int> GetFrameRateLimit() { return sFrameRateLimit; }

    /**
     * @brief ゲームループのフレームレート上限を設定する
     * @param limit 上限（FPS）。std::nulloptまたは0以下を渡すと上限なしになる
     */
    static void SetFrameRateLimit(std::optional<int> limit)
    {
        // 0以下の上限では1フレームの長さが求められないため、上限なしとして扱う。
        if (limit && *limit <= 0)
        {
            limit.reset();
        }
        sFrameRateLimit = limit;
    }

private:
    inline static bool sIsVSyncEnabled = true;           ///< trueならPresentでモニターの画面更新を待つ
    inline static std::optional<int> sFrameRateLimit;    ///< ゲームループのフレームレート上限（FPS）。上限なしはstd::nullopt
};
