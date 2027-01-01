#include "ResultScene.h"

#include "InputActions.h"
#include "TitleScene.h"
#include "UIDrawer.h"

#include <format>

// ════════════════════════════════════════════════════════════════════
// 構築
//   受け取った値をそのまま持つだけ
//   初期化子リストで書くのは、メンバを「作ってから代入」ではなく
//   「最初からその値で作る」ため
// ════════════════════════════════════════════════════════════════════
ResultScene::ResultScene(int score, int coinsCollected, int coinsTotal,
	float playTime, bool isCleared)
	: score_(score)
	, coinsCollected_(coinsCollected)
	, coinsTotal_(coinsTotal)
	, playTime_(playTime)
	, isCleared_(isCleared) {}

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
		ChangeScene(std::make_unique<TitleScene>());
	}
}

// ════════════════════════════════════════════════════════════════════
// このシーンにしか無いものを描く
//   文字は UIDrawer が Renderer の中で描くので、ここは空
// ════════════════════════════════════════════════════════════════════
void ResultScene::Draw(const CameraData&) {}