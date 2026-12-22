#pragma once

#include "../DirectXFrameworkVer2/Source/System/GameLoop/GameTime.h"
#include <type_traits>

/**
 * @brief テストで指定した時間を設定して、通常のランタイム更新を呼ぶ
 * @param target 更新するシーン・オブジェクト・コンポーネントへの参照またはポインタ
 * @param deltaTime テストで進めるフレーム時間（秒）
 */
template<typename Target>
void StepRuntime(Target&& target, float deltaTime)
{
    Time::BeginFrame(deltaTime);
    if constexpr (std::is_pointer_v<std::remove_reference_t<Target>>)
    {
        target->UpdateRuntime();
    }
    else
    {
        target.UpdateRuntime();
    }
}
