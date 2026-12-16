#pragma once

#include <cmath>
#include <cstdint>

class Time final
{
    enum class GamePauseState
    {
        Running,
        Paused,
        ResumePending
    };

public:
    Time() = delete;

    /** @brief オブジェクトの更新中に限り、倍率を適用した経過時間を使う */
    class ScopedDeltaTime final
    {
    public:
        /**
         * @brief 更新範囲へ入る前の経過時間を保存し、同じフレームの別オブジェクトへ倍率が残らないようにする
         * 今の sDeltaTime の値を mPreviousDeltaTime にコピー
         * @param deltaTime この更新範囲で使用する経過時間（秒）
         */
        explicit ScopedDeltaTime(float deltaTime)
            : mPreviousDeltaTime(sDeltaTime)
        {
            sDeltaTime = deltaTime;
        }

        ~ScopedDeltaTime() { sDeltaTime = mPreviousDeltaTime; }

        ScopedDeltaTime(const ScopedDeltaTime&) = delete;
        ScopedDeltaTime& operator=(const ScopedDeltaTime&) = delete;

    private:
        float mPreviousDeltaTime;
    };

    /**
     * @brief 今回のランタイム更新で共有するフレーム時間を設定する
     * @param deltaTime 前フレームからの経過時間（秒）
     */
    static void BeginFrame(float deltaTime)
    {
        if (sGamePauseState == GamePauseState::ResumePending) sGamePauseState = GamePauseState::Running;
        ++sFrameNumber;
        sFrameDeltaTime = deltaTime;
        sDeltaTime = deltaTime;
        sFrameTimeScale = sTimeScale;
    }

    /**
     * @brief 全体倍率を予約し、同じフレーム内では全オブジェクトに同じ倍率を使う
     * @param timeScale 次のフレームから使う倍率。0ならゲーム時間を停止する
     */
    static void SetTimeScale(float timeScale)
    {
        if (std::isfinite(timeScale) && timeScale >= 0.0f) sTimeScale = timeScale;
    }

    /** @return 次のBeginFrameで適用される全体倍率 */
    static float GetTimeScale() { return sTimeScale; }
    static void SetGamePaused(bool isPaused)
    {
        sGamePauseState = isPaused ? GamePauseState::Paused : GamePauseState::Running;
    }

    /** @brief 解除操作をゲームに渡さないよう、次のBeginFrameから設定済みの倍率でゲーム時間を進める */
    static void RequestGameResume()
    {
        if (sGamePauseState == GamePauseState::Paused) sGamePauseState = GamePauseState::ResumePending;
    }

    /** @return Play の BeginFrame ごとに進む番号。同じフレームの更新を識別する */
    static std::uint64_t GetFrameNumber() { return sFrameNumber; }

    static float GetUnscaledDeltaTime() { return sFrameDeltaTime; }
    /** @return ポーズ中は0、それ以外は確定済みの全体倍率と個別倍率を適用した経過時間（秒） */
    static float GetDeltaTime()
    {
        return sGamePauseState == GamePauseState::Running ? sDeltaTime * sFrameTimeScale : 0.0f;
    }

private:
    inline static std::uint64_t sFrameNumber = 0; ///< 停止中を含め、Play の BeginFrame を数える
    inline static float sFrameDeltaTime = 0.0f;
    inline static float sDeltaTime = 0.0f;
    inline static float sTimeScale = 1.0f;
    inline static float sFrameTimeScale = 1.0f;
    inline static GamePauseState sGamePauseState = GamePauseState::Running;
};
