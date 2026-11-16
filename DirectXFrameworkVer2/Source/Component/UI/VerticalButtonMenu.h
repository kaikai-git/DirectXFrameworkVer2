#pragma once

#include <vector>

class Button;
class GameObject;
class Image;
class RectTransform;

/**
 * @brief 縦に並んだボタンの選択状態を、上下入力とマウス選択の両方から同期する
 *
 * タイトルとゲームオーバーのように、キーボード・ゲームパッドとマウスを併用するメニューで使う。
 * 選択中のボタンの左に矢印を出し、どの項目を選んでいるかを示す。ボタン自体の色は変えない。
 * ボタンと矢印の寿命はシーン側が管理するため、利用側はそれらの破棄後にこのクラスの関数を呼ばないこと。
 */
class VerticalButtonMenu
{
private:
	std::vector<Button*> mButtons;			//上から順に並んだボタン。未解決の項目はnullptr
	int mSelectedIndex = 0;					//現在選択しているボタン番号
	float mPreviousVerticalInput = 0.0f;	//上下入力を1回ずつ処理するための前フレーム値
	RectTransform* mSelectionArrowRect = nullptr;	//選択中の項目を示す矢印の配置
	Image* mSelectionArrowImage = nullptr;			//選択中の項目を示す矢印の表示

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

	/**
	 * @brief 選択中の項目を示す矢印を設定する
	 *
	 * 矢印の座標はボタンの座標から求めるため、矢印はボタンと同じ親の下に置くこと。
	 * @param arrowObject RectTransformとImageを持つ矢印のGameObject。nullptrなら矢印を使わない
	 */
	void SetSelectionArrow(GameObject* arrowObject);

	/**
	 * @brief 矢印を選択中のボタンの左へ移動し、選択中のボタンが無ければ隠す
	 *
	 * マウスによる選択はButtonの更新で変わるため、全Componentの更新が終わった後のDrawUIから呼ぶ。
	 */
	void UpdateSelectionArrow();

	/**
	 * @brief 選択状態に関係なく矢印を隠す
	 *
	 * メニューを出す前や、項目を決定してシーンを切り替えている間に矢印だけが残らないようにする。
	 */
	void HideSelectionArrow();
};
