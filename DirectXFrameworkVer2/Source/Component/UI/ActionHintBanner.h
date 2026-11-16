#pragma once

#include "Component.h"
#include "DeviceKeyIcon.h"
#include "Mapping.h"
#include "GameObject/GameObjectReference.h"
#include <SimpleMath.h>
#include <string>

class Image;
class UIText;

/**
 * @brief 画面上部の帯に、現在の操作デバイスに対応するキー画像と操作名を並べて表示する操作案内
 *
 * いつ出すかは呼び出し側（CrouchTutorialTriggerなど）が決め、このComponentはShow・Hideに従って
 * フェードと表示内容だけを扱う。案内の種類が増えても、表示の部品と見た目はこのComponentを使い回せる。
 * 描画は参照先のImageとUITextで行う。
 */
class ActionHintBanner : public Component
{
	DECLARE_COMPONENT(ActionHintBanner)

public:

	ActionHintBanner(GameObject* owner, int updateOrder = 100);
	/** @brief Edit用の配置確認表示を、Play開始時には未表示の状態として隠す */
	void StartRuntime() override;
	void UpdateRuntime(float deltaTime) override;

	/**
	 * @brief 案内の内容を差し替え、現在の不透明度からフェードインを始める
	 * @param label 帯に表示する操作名（UTF-8）
	 * @param keyboardIconKey キーボード・マウス操作中に表示するキー画像のアセット名
	 * @param gamepadIconKey ゲームパッド操作中に表示するボタン画像のアセット名
	 */
	void Show(const std::string& label, const std::string& keyboardIconKey, const std::string& gamepadIconKey);
	/** @brief 表示中の案内を、現在の不透明度からフェードアウトさせる */
	void Hide();
	bool IsShowing() const { return mState != BannerState::Hidden; }	//フェード中も含めて案内を出している状態か

private:
	enum class BannerState
	{
		Hidden,		//非表示
		FadingIn,	//フェードイン中
		Shown,		//表示しきった状態
		FadingOut,	//フェードアウト中
	};

	GameObjectReference mBackgroundObject;	//帯を描くImageのオブジェクト
	GameObjectReference mKeyIconObject;		//キー画像を描くImageのオブジェクト
	GameObjectReference mLabelTextObject;	//操作名を描くUITextのオブジェクト
	float mFadeInDuration = 0.25f;			//フェードインにかける秒数
	float mFadeOutDuration = 0.4f;			//フェードアウトにかける秒数
	// この操作の割り当て中だけ案内を見せる。別の割り当て中は案内しているキーを押しても反応しないため、見た目だけ隠す。
	// ゲーム中の操作案内はPlayer、クリア後のタイトルへ戻る案内のようにUI操作のキーを示す場合はUIにする。
	ActionMap mVisibleActionMap = ActionMap::Player;

	Image* mBackground = nullptr;
	Image* mKeyIcon = nullptr;
	UIText* mLabelText = nullptr;
	// フェードはこの色のαに不透明度を掛けて表す。シーンで設定した色を崩さないよう、Play開始時の色を基準として保持する
	DirectX::SimpleMath::Color mBackgroundBaseColor = DirectX::SimpleMath::Color(1.0f, 1.0f, 1.0f, 1.0f);
	DirectX::SimpleMath::Color mKeyIconBaseColor = DirectX::SimpleMath::Color(1.0f, 1.0f, 1.0f, 1.0f);

	BannerState mState = BannerState::Hidden;
	float mOpacity = 0.0f;					//フェードによる現在の不透明度（0～1）
	std::string mKeyboardIconKey;			//Showで指定されたキーボード用の画像
	std::string mGamepadIconKey;			//Showで指定されたゲームパッド用の画像
	DeviceKeyIcon mKeyIconApplier;			//操作デバイスに合わせてキー画像を差し替える

	/** @brief 表示部品を取得し、フェードの基準にするシーン上の色を記録する */
	void ResolveReferences();
	/**
	 * @brief 状態に応じて不透明度を進め、フェードを終えたら次の状態へ移る
	 * @param deltaTime 前フレームからの経過時間
	 */
	void UpdateFade(float deltaTime);
	/**
	 * @brief 不透明度を各部品へ反映し、見えない間は描画部品ごと無効にする
	 * @param opacity 反映する不透明度（0～1）
	 */
	void ApplyOpacity(float opacity);
};

/**
 * @brief 1つの操作の案内に必要な設定（出す帯・操作名・キー画像）をまとめたもの
 *
 * 案内を出すタイミングはTriggerごとに違うが、何をどの帯に出すかの持ち方は同じになる。
 * しゃがみ・歩き・走りなど案内の種類が増えても各Triggerで同じ変数を並べ直さずに済むよう、ここで共有する。
 */
struct ActionHint
{
	GameObjectReference bannerObject;	//案内を出すActionHintBannerのオブジェクト
	std::string label;					//帯に表示する操作名（UTF-8）
	std::string keyboardIconKey;		//キーボード・マウス操作中に表示するキー画像
	std::string gamepadIconKey;			//ゲームパッド操作中に表示するボタン画像
	ActionHintBanner* banner = nullptr;	//ResolveBannerで取得した表示先。見つからなければnullptr

	/**
	 * @brief bannerObjectから表示先のActionHintBannerを取得する
	 * @param fallbackObject bannerObjectが未設定の時に代わりに使うオブジェクト。nullptrなら代わりは使わない
	 */
	void ResolveBanner(GameObject* fallbackObject = nullptr);
	/** @brief この案内の内容で帯のフェードインを始める。表示先が無ければ何もしない */
	void Show() const;
	/** @brief 帯をフェードアウトさせる。表示先が無ければ何もしない */
	void Hide() const;
};
