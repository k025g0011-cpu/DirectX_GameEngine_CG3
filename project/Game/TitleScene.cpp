#include "TitleScene.h"

#include <memory>

#include "Editor.h"
#include "GameScene.h"
#include "InputActions.h"
#include "LightComponent.h"
#include "MeshRenderer.h"
#include "Model.h"
#include "ModelManager.h"
#include "AudioManager.h"
#include "Rotator.h"
#include "UIDrawer.h"
#include "FontAtlas.h"

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

// ════════════════════════════════════════════════════════════════════
// 初期化
//   見分けがつくよう、GameScene とは違うものを置く
// ════════════════════════════════════════════════════════════════════
void TitleScene::OnInitialize() {

	//   Load は読み込み済みなら使い回すので、何度行き来しても増えない
	Model* suzanneModel = context_.modelManager->Load("resources/suzanne.obj");

	GameObject* logo = CreateObjectFromModel("TitleLogo", suzanneModel);
	logo->AddComponent<Rotator>();

	//   明かりが無いと真っ暗なので1つ置く
	GameObject* sun = CreateGameObject("Sun");
	sun->GetTransform().rotate =
		MakeRotateAxisAngleQuaternion({ 1.0f, 0.0f, 0.0f }, kPi / 2.0f);
	sun->AddComponent<DirectionalLightComponent>();

	//   決定音を先に読み込んでおく
	//     鳴らす瞬間に読むと、そのフレームだけ処理落ちする
	decideSeHandle_ = context_.audioManager->Load("resources/audio/fanfare.wav");
}

// ════════════════════════════════════════════════════════════════════
// 更新
//   Scene::Update() の ② から呼ばれる（オブジェクトの更新より前）
//   ここで予約しても、このフレームの残りは今のシーンのまま進む
//     実際に切り替わるのは、描画まで終わったフレームの最後
// ════════════════════════════════════════════════════════════════════
void TitleScene::OnUpdate() {

	// ────────────────────────────────────────────────────────────────
	// タイトルの表示
	//   毎フレーム積み直す。消す処理は要らない（呼ぶのをやめれば消える）
	// ────────────────────────────────────────────────────────────────
	UIDrawer& ui = *context_.uiDrawer;

	//   画面の大きさは決め打ちにしない。ウィンドウを変えても中央に来る
	const float centerX = ui.GetScreenSize().x * 0.5f;

	ui.DrawString(L"MY GAME", { centerX, 120.0f }, 64.0f,
		{ 1.0f, 1.0f, 1.0f, 1.0f }, TextAlign::Center);

	// ────────────────────────────────────────────────────────────────
	// 選択を動かす
	//   キー・十字キー・スティックのどれでも、同じ1行で扱える
	// ────────────────────────────────────────────────────────────────
	constexpr int kMenuCount = 2;

	const InputActions& actions = *context_.inputActions;

	if (actions.IsAxisTriggered("MoveY", false)) {   // 下（−側）
		++menuIndex_;
	}
	if (actions.IsAxisTriggered("MoveY", true)) {    // 上（＋側）
		--menuIndex_;
	}

	//   端まで行ったら反対側へ回り込む
	//     負の数でも正しく回るよう、いったん足してから余りを取る
	menuIndex_ = (menuIndex_ + kMenuCount) % kMenuCount;

	// ────────────────────────────────────────────────────────────────
	// ボタンを並べる
	// ────────────────────────────────────────────────────────────────
	const Vector2 buttonSize{ 280.0f, 56.0f };
	const float buttonLeft = centerX - buttonSize.x * 0.5f;

	if (ui.Button(L"はじめる", { buttonLeft, 240.0f }, buttonSize, menuIndex_ == 0)) {

		//   AudioManager は Framework が持っているので、
		//   このシーンが消えても音は鳴り続ける
		context_.audioManager->PlaySE(decideSeHandle_);

		ChangeScene(std::make_unique<GameScene>());
	}

	if (ui.Button(L"おわる", { buttonLeft, 312.0f }, buttonSize, menuIndex_ == 1)) {
		context_.audioManager->PlaySE(decideSeHandle_);
		//   終了のしかたは、まだ用意していない（下の解説を参照）
	}

	ui.DrawString(L"上下で選択 / 決定で実行", { centerX, 400.0f }, 18.0f,
		{ 0.6f, 0.6f, 0.6f, 1.0f }, TextAlign::Center);
}

// ════════════════════════════════════════════════════════════════════
// このシーンにしか無いものを描く
//   引数名を書かないのは、使わないため（警告を出さずに「未使用」を示す）
// ════════════════════════════════════════════════════════════════════
void TitleScene::Draw(const CameraData&) {
	//   いまは何も無い。オブジェクトは Renderer が描き終えている
}

// ════════════════════════════════════════════════════════════════════
// このシーン固有のパネル
// ════════════════════════════════════════════════════════════════════
void TitleScene::DrawPanels(Editor& editor) {
#ifdef USE_IMGUI

	if (editor.BeginPanel(EditorPanel::Settings)) {

		ImGui::Text("タイトル画面");
		ImGui::Separator();

		//   進行そのものは OnUpdate が持つ。ここは案内を出すだけ
		//     ボタンに持たせると、ImGui が消える Release で進めなくなる
		ImGui::TextDisabled("上下で選択 / 決定キー・Aボタンで実行");
	}
	editor.EndPanel();

#endif
}