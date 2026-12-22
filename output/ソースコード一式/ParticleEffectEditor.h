#pragma once
#include <string>

/**
 * @brief パーティクル設定の選択・編集・保存を行うInspector用のGUI
 *
 * 設定はParticleEffectLibraryで共有しているため、ここで値を変えると同じ設定を使う全てのパーティクルへその場で反映される。
 * ParticleEmitterと用途ごとのComponent（鉈の火花など）のどちらからも同じ操作で調整できるよう、GUIをここへまとめる。
 * 保持するのは別名保存の入力欄だけで、設定の値は持たない。
 */
class ParticleEffectEditor
{
public:
	/**
	 * @brief 設定名の選択欄と、選んだ設定の編集欄・保存ボタンを表示する
	 * @param label 見出しとImGuiのIDに使う名前。同じComponentで複数表示する場合は別の名前にする
	 * @param effectName 選択中の設定名。別の設定を選ぶか別名で保存すると書き換わる
	 * @return 設定名を変えた場合はtrue
	 */
	bool Draw(const char* label, std::string& effectName);

private:
	char mNewName[64]{};	//別名で保存するときの入力中の名前
	std::string mStatus;	//直前の保存・読み込みの結果。成功したかを画面で確かめられるように表示する
};
