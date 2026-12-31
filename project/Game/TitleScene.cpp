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

	ui.DrawString(L"スペース または Aボタンで かいし", { centerX, 220.0f }, 24.0f,
		{ 0.8f, 0.8f, 0.8f, 1.0f }, TextAlign::Center);

	if (context_.inputActions->IsTriggered("Submit")) {

		//   AudioManager は Framework が持っているので、
		//   このシーンが消えても音は鳴り続ける
		context_.audioManager->PlaySE(decideSeHandle_);

		ChangeScene(std::make_unique<GameScene>());
	}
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
		ImGui::TextDisabled("SPACE キーでゲーム開始");
	}
	editor.EndPanel();

#endif
}