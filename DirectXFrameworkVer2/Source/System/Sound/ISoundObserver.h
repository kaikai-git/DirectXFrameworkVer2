#pragma once

struct SoundEventA;

class ISoundObserver
{
public:
    virtual ~ISoundObserver() = default;

    /**
     * @brief ゲーム内で音イベントが発生したときに呼ばれる
     */
    virtual void OnSoundEmitted(const SoundEventA& soundEvent) = 0;
    virtual void Update(float deltaTime) = 0;
};
