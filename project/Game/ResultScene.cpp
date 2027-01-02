#include "ResultScene.h"

#include "InputActions.h"
#include "SceneNames.h"
#include "UIDrawer.h"

#include <format>

#include "externals/nlohmann/json.hpp"

// ════════════════════════════════════════════════════════════════════
// 前のシーンから引き継いだ値を受け取る
//   OnInitialize より前に呼ばれる
//   文字列で受け取るので、どのシーンが送ってきたかを知らなくてよい
//   項目が無ければ既定のまま。壊れた文字列でも落ちない
// ════════════════════════════════════════════════════════════════════
void ResultScene::OnReceiveParams(const std::string& params) {

	const Json in = Json::parse(params, nullptr, false);

	if (in.is_discarded()) {
		return;
	}

	score_ = in.value("score", score_);
	coinsCollected_ = in.value("coinsCollected", coinsCollected_);
	coinsTotal_ = in.value("coinsTotal", coinsTotal_);
	playTime_ = in.value("playTime", playTime_);
	isCleared_ = in.value("isCleared", isCleared_);
}

// ════════════════════════════════════════════════════════════════════
// 初期化
//   置くものが無いので空。カメラも要らない（編集カメラで映る）
// ════════════════════════════════════════════════════════════════════
void ResultScene::OnInitialize() {}

// ════════════════════════════════════════════════════════════════════
// 毎フレーム
//   文字を積んで、決定待ち
// ════════════════════════════════════════════════════════════════════
void ResultScene::OnUpdate() {

	UIDrawer& ui = *context_.uiDrawer;
	const Vector2 screen = ui.GetScreenSize();

	//   中央に揃えるので、横位置は全部これを使う
	const float centerX = screen.x * 0.5f;

	// ───── 見出し ─────
	ui.DrawString(isCleared_ ? L"CLEAR" : L"GAME OVER",
		{ centerX, 120.0f }, 64.0f,
		isCleared_
		? Vector4{ 1.0f, 0.9f, 0.4f, 1.0f }
		: Vector4{ 1.0f, 0.4f, 0.4f, 1.0f },
		TextAlign::Center);

	// ───── 結果 ─────
	const Vector4 textColor{ 1.0f, 1.0f, 1.0f, 1.0f };

	ui.DrawString(std::format("SCORE   {:06d}", score_),
		{ centerX, 280.0f }, 32.0f, textColor, TextAlign::Center);

	ui.DrawString(std::format("COIN    {} / {}", coinsCollected_, coinsTotal_),
		{ centerX, 330.0f }, 32.0f, textColor, TextAlign::Center);

	ui.DrawString(std::format("TIME    {:.1f}", playTime_),
		{ centerX, 380.0f }, 32.0f, textColor, TextAlign::Center);

	// ───── 案内 ─────
	ui.DrawString(L"決定キー / Aボタンでタイトルへ",
		{ centerX, screen.y - 80.0f }, 24.0f,
		{ 0.8f, 0.8f, 0.8f, 1.0f }, TextAlign::Center);

	if (context_.inputActions->IsTriggered("Submit")) {
		ChangeScene(SceneName::kTitle);
	}
}

// ════════════════════════════════════════════════════════════════════
// このシーンにしか無いものを描く
//   文字は UIDrawer が Renderer の中で描くので、ここは空
// ════════════════════════════════════════════════════════════════════
void ResultScene::Draw(const CameraData&) {}