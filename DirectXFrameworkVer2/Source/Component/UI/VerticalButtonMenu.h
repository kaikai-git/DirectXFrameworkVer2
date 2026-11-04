#pragma once

#include <vector>

class Button;

/**
 * @brief 縦に並んだボタンの選択状態を、上下入力とマウス選択の両方から同期する
 *
 * タイトルとゲームオーバーのように、キーボード・ゲームパッドとマウスを併用するメニューで使う。
 * ボタンの寿命はシーン側が管理するため、利用側はボタンの破棄後にUpdateやSelectを呼ばないこと。
 */
class VerticalButtonMenu
{
private:
	std::vector<Button*> mButtons;			//上から順に並んだボタン。未解決の項目はnullptr
	int mSelectedIndex = 0;					//現在選択しているボタン番号
	float mPreviousVerticalInput = 0.0f;	//上下入力を1回ずつ処理するための前フレーム値

public:
	/**
	 * @brief 選択対象のボタンを設定する
	 * @param buttons 上から順に並んだボタン。シーン参照切れの項目はnullptrでよい
	 */
	void SetButtons(std::vector<Button*> buttons);

	/**
	 * @brief キーボード・ゲームパッドの選択位置を更新してButtonへ反映する
	 * @param buttonIndex 選択するボタン番号。範囲外は反対側の端へ回り込む
	 */
	void Select(int buttonIndex);

	/**
	 * @brief 上下入力を一回ずつ選択へ反映し、マウス選択時は内部位置を同期する
	 */
	void Update();
};
