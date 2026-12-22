#pragma once

#include "InputSystem.h"
#include <string>

class Image;

/**
 * @brief 操作中のデバイスに合わせて、キーボード用とゲームパッド用のキー画像を切り替える
 *
 * 取得プロンプトや長押しの操作ガイドなど、押すキーを画像で示すUIで共通に使う。
 * 画像の差し替えはテクスチャの取得を伴うため、表示先・デバイス・画像のいずれかが変わった時だけ行う。
 */
class DeviceKeyIcon
{
public:
	/**
	 * @brief 現在の操作デバイスに対応する画像を表示先へ反映する
	 * @param target 画像を表示するImage。nullptrなら何もしない
	 * @param keyboardIconKey キーボード・マウス操作中に表示する画像のアセット名
	 * @param gamepadIconKey ゲームパッド操作中に表示する画像のアセット名
	 */
	void Apply(Image* target, const std::string& keyboardIconKey, const std::string& gamepadIconKey);
	/** @brief Play開始時などに、次のApplyで必ず画像を設定し直すよう反映済みの記録を消す */
	void Reset();

private:
	// 表示先が差し替わった場合は、同じ画像キーでも新しいUI要素へ設定し直す必要があるため、反映先も記録する
	const Image* mAppliedTarget = nullptr;
	DeviceType mAppliedDevice = DeviceType::GamePad;
	std::string mAppliedIconKey;
};
