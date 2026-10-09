#include "../DirectXFrameworkVer2/Source/System/Sound/BGMFader.h"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace
{
	/**
	 * @brief 条件が崩れた場合にテストを失敗として報告する
	 * @param condition 検証する条件
	 * @param message 失敗時の説明
	 */
	void Require(bool condition, const char* message)
	{
		if (!condition)
		{
			throw std::runtime_error(message);
		}
	}

	/**
	 * @brief 音量計算の丸め誤差を許容して期待値と比較する
	 * @param actual 実際の音量
	 * @param expected 期待する音量
	 * @return 差が許容範囲内ならtrue
	 */
	bool Near(float actual, float expected)
	{
		return std::fabs(actual - expected) < 0.0001f;
	}
}

/**
 * @brief 音声デバイスを使わずにBGMの音量推移と停止通知を検証する
 * @return すべて成功した場合は0
 */
int main()
{
	try
	{
		BGMFader fader;
		constexpr BGM_LABEL title = BGM_LABEL::TITLE_A;
		constexpr BGM_LABEL chase = BGM_LABEL::CHASE;

		fader.StartFade(title, 1.0f, 1.0f, false);
		fader.Update(0.5f);
		Require(Near(fader.GetVolume(title), 0.5f), "1秒フェードの中間音量");
		fader.Update(0.5f);
		Require(Near(fader.GetVolume(title), 1.0f), "1秒フェードの終点");
		fader.Update(1.0f);
		Require(Near(fader.GetVolume(title), 1.0f), "目標音量を超えない");

		fader.StartFade(title, 0.0f, 1.0f, true);
		fader.Update(0.5f);
		Require(!fader.ConsumeStopRequest(title), "無音になる前は停止しない");
		fader.Update(0.5f);
		Require(Near(fader.GetVolume(title), 0.0f), "停止時は無音になる");
		Require(fader.ConsumeStopRequest(title), "無音で停止を通知する");
		Require(!fader.ConsumeStopRequest(title), "停止通知は一度だけ");
		fader.Update(1.0f);
		Require(!fader.ConsumeStopRequest(title), "停止通知は再発しない");

		fader.StartFade(chase, 1.0f, 0.0f, false);
		Require(Near(fader.GetVolume(chase), 1.0f), "0秒フェードは即時反映する");
		fader.StartFade(chase, 0.0f, 0.0f, true);
		Require(Near(fader.GetVolume(chase), 0.0f), "0秒フェードアウトは即時反映する");
		Require(fader.ConsumeStopRequest(chase), "0秒でも停止を通知する");

		fader.SetVolumeImmediately(title, 1.0f);
		fader.StartFade(title, 0.0f, 1.0f, true);
		fader.Update(0.5f);
		fader.StartFade(title, 1.0f, 1.0f, false);
		Require(Near(fader.GetVolume(title), 0.5f), "再フェード時に現在音量を保つ");
		fader.Update(0.25f);
		Require(Near(fader.GetVolume(title), 0.625f), "現在音量から上昇する");
		Require(!fader.ConsumeStopRequest(title), "フェードの反転で停止予約を消す");

		fader.StartFade(chase, 0.0f, 1.0f, true);
		fader.Reset();
		Require(Near(fader.GetVolume(title), 0.0f), "Resetはタイトルの音量を消す");
		Require(Near(fader.GetVolume(chase), 0.0f), "Resetは追跡の音量を消す");
		Require(!fader.IsStopping(chase), "Resetは停止予約を消す");
		Require(!fader.ConsumeStopRequest(chase), "Reset後に停止通知は出ない");
		std::cout << "BGMFaderTests passed\n";
		return 0;
	}
	catch (const std::exception& error)
	{
		std::cerr << error.what() << '\n';
		return 1;
	}
}
