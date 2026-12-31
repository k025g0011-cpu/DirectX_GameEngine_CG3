#include "GameScene.h"

#include "Editor.h"
#include "GameTime.h"
#include "Input.h"
#include "Model.h"
#include "ModelManager.h"
#include "PrimitiveDrawer.h"
#include "PrimitiveModel.h"
#include "Quaternion.h"
#include "TextureManager.h"
#include "WinApp.h"
#include "GameTag.h" 
#include "UIDrawer.h"
#include "InputActions.h"

// コンポーネントファイル
#include "LightComponent.h"
#include "MeshRenderer.h"
#include "ParticleEmitter.h"
#include "Rotator.h"
#include "LifecycleProbe.h"


#include <cmath>        // std::sin


#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

// ════════════════════════════════════════════════════════════════════
// 初期化
//   このシーンに何を出すかを決める場所
// ════════════════════════════════════════════════════════════════════
void GameScene::OnInitialize() {

	//   context_ の設定とカメラの初期化は Scene::Initialize が済ませている
	//   エディタへのシーン登録は Framework::SetScene が済ませている
	//     ここは「このシーンに何を置くか」だけを書く

	// ════════════════════════════════════════
	// モデルを用意する
	//   ModelManager が所有するので、ここはポインタを借りるだけ
	// ════════════════════════════════════════
	//   メンバにするのは「あとで中身を触るモデル」だけ
	//     sphereModel_ は OnLateUpdate で UV を書き換えるのでメンバ
	sphereModel_ = context_.modelManager->Create("Sphere16",
		PrimitiveModel::CreateSphere(16, "resources/uvChecker.png"));

	//   suzanne は置くだけなので、借りた先をその場で使い切る
	Model* suzanneModel = context_.modelManager->Load("resources/suzanne.obj");

	// ════════════════════════════════════════
	// オブジェクトを配置する
	//   「箱を作る → 位置を決める → 機能を足す」の3手順
	//
	//   作ったあと触らないオブジェクトはローカル変数で受ける
	//     メンバにすると「あとで使うのかな」と読む人を迷わせる
	// ════════════════════════════════════════
	GameObject* sphere1 = CreateGameObject("Sphere1");
	sphere1->GetTransform().translate = { 0.0f, 0.0f, 0.0f };
	sphere1->AddComponent<MeshRenderer>(sphereModel_);
	sphere1->AddComponent<Rotator>();
	sphere1->SetTag(GameTag::kTarget);

	sphere1->AddComponent<LifecycleProbe>();

	GameObject* sphere2 = CreateGameObject("Sphere2");
	sphere2->GetTransform().translate = { 0.0f, 3.0f, 0.0f };
	sphere2->AddComponent<MeshRenderer>(sphereModel_);
	sphere2->SetTag(GameTag::kTarget);

	//   読み込んだ suzanne も1体置いておく（今まで読むだけで置いていなかった）
	GameObject* suzanne = CreateObjectFromModel("Suzanne", suzanneModel);
	suzanne->GetTransform().translate = { 3.0f, 0.0f, 0.0f };
	suzanne->SetTag(GameTag::kTarget);

	// ════════════════════════════════════════
	// コンポーネントの確認場所
	// ════════════════════════════════════════



	// ════════════════════════════════════════
	// パーティクル
	//   他のオブジェクトと同じ3手順：箱を作る → 位置を決める → 機能を足す
	// ════════════════════════════════════════
	GameObject* testParticle = CreateGameObject("testParticle");
	testParticle->GetTransform().translate = { 0.0f, 5.0f, 0.0f };
	testParticle->AddComponent<ParticleEmitter>();

	// ════════════════════════════════════════
	// HUD で使うテクスチャ
	//   Load は読み込み済みなら番号を返すだけ。ここで1回取っておく
	// ════════════════════════════════════════
	uvCheckerTextureIndex_ = context_.textureManager->Load("resources/uvChecker.png");
	particleTextureIndex_ = context_.textureManager->Load("resources/particle.png");

	// ════════════════════════════════════════
	// ライトを「オブジェクト」として置く
	//   他のオブジェクトと同じ3手順：箱を作る → 位置と向きを決める → 機能を足す
	//
	//   定数バッファは Renderer が持っている。ここは「置く」だけでよい
	//     Renderer::CollectLights が毎フレーム、
	//     シーン内の LightComponent を探して GPU へ詰めてくれる
	// ════════════════════════════════════════

	//   太陽（真上から下へ）。+Z を下に向けるので X 軸まわりに 90度
	GameObject* sunObject = CreateGameObject("Sun");
	sunObject->GetTransform().translate = { 0.0f, 5.0f, 0.0f };
	sunObject->GetTransform().rotate =
		MakeRotateAxisAngleQuaternion({ 1.0f, 0.0f, 0.0f }, kPi / 2.0f);
	sunObject->AddComponent<DirectionalLightComponent>();
	sunObject->SetTag(GameTag::kLight);

	//   点光源
	GameObject* lampObject = CreateGameObject("Lamp");
	lampObject->GetTransform().translate = { 0.0f, 2.0f, 0.0f };
	lampObject->AddComponent<PointLightComponent>();
	lampObject->SetTag(GameTag::kLight);

	//   スポットライト。真下を向かせると床に円が落ちて見やすい
	GameObject* spotObject = CreateGameObject("Spot");
	spotObject->GetTransform().translate = { 0.0f, 4.0f, 0.0f };
	spotObject->GetTransform().rotate =
		MakeRotateAxisAngleQuaternion({ 1.0f, 0.0f, 0.0f }, kPi / 2.0f);
	spotObject->AddComponent<SpotLightComponent>();
	spotObject->SetTag(GameTag::kLight);
}

// ════════════════════════════════════════════════════════════════════
// ゲームのロジックと HUD
//   UIDrawer に積むだけで、実際に描くのは Renderer
//   毎フレーム積み直すので、消す処理は要らない
// ════════════════════════════════════════════════════════════════════
void GameScene::OnUpdate() {

	UIDrawer& ui = *context_.uiDrawer;
	const Vector2 screen = ui.GetScreenSize();

	hudTimer_ += context_.gameTime->GetDeltaTime();

	// ────────────────────────────────────────────────────────────────
	// 左上：プレイヤーの状態
	//   下地 → 文字 → バー の順に積む。後に積んだものが上に乗る
	// ────────────────────────────────────────────────────────────────
	ui.DrawRect({ 16.0f, 16.0f }, { 288.0f, 80.0f }, { 0.0f, 0.0f, 0.0f, 0.55f });

	ui.DrawString(L"PLAYER", { 28.0f, 24.0f }, 20.0f);

	//   時間でゆっくり増減させて、毎フレーム積み直されていることを見る
	const float hp = 0.5f + 0.5f * std::sin(hudTimer_);

	ui.DrawProgressBar({ 28.0f, 54.0f }, { 264.0f, 24.0f }, hp,
		{ 0.9f, 0.25f, 0.25f, 1.0f }, { 0.15f, 0.15f, 0.15f, 1.0f });

	// ────────────────────────────────────────────────────────────────
	// 右上：スコア（右端でそろえる）
	// ────────────────────────────────────────────────────────────────
	ui.DrawString(L"SCORE\n0012340", { screen.x - 20.0f, 20.0f }, 26.0f,
		{ 1.0f, 1.0f, 1.0f, 1.0f }, TextAlign::Right);

	// ────────────────────────────────────────────────────────────────
	// 左下：アイテム欄。同じ画像を3枚並べる
	//   プールが使い回されていることの確認にもなる
	// ────────────────────────────────────────────────────────────────
	for (int slot = 0; slot < 3; ++slot) {

		const float x = 20.0f + slot * 76.0f;
		const float y = screen.y - 96.0f;

		ui.DrawRect({ x, y }, { 68.0f, 68.0f }, { 1.0f, 1.0f, 1.0f, 0.15f });
		ui.DrawImage(particleTextureIndex_, { x + 6.0f, y + 6.0f }, { 56.0f, 56.0f });
	}

	// ────────────────────────────────────────────────────────────────
	// 中央下：画像の左上 1/4 だけを切り出して描く
	// ────────────────────────────────────────────────────────────────
	const Vector2 resolution = context_.textureManager->GetTextureSize(uvCheckerTextureIndex_);

	ui.DrawImageRect(uvCheckerTextureIndex_,
		{ screen.x * 0.5f - 64.0f, screen.y - 180.0f }, { 128.0f, 128.0f },
		{ 0.0f, 0.0f }, { resolution.x * 0.5f, resolution.y * 0.5f });

	ui.DrawString(L"きりだし 1/4", { screen.x * 0.5f, screen.y - 44.0f }, 20.0f,
		{ 0.7f, 0.9f, 1.0f, 1.0f }, TextAlign::Center);
}

// ════════════════════════════════════════════════════════════════════
// 更新
//   値を変えるだけ。描画コマンドは積まない
// ════════════════════════════════════════════════════════════════════
void GameScene::OnLateUpdate() {

	//   カメラの更新と全オブジェクトの更新は Scene::Update が済ませている
	//   ここに来た時点で、オブジェクトの位置は今フレームの最終値になっている

	// ════════════════════════════════════════
	// UVTransform を反映する
	//
	//   ライト集めは Renderer::CollectLights へ移した
	//     Renderer::Render は Framework::Run の中で scene_->Update() より
	//     後に走るので、ライトの位置は今フレームの最終値のまま読まれる
	//     「1フレーム古くなる」問題は、場所が変わっても起きていない
	// ════════════════════════════════════════
	const Matrix4x4 uvTransformMatrixModel = MakeUVMatrix(uvTransformModel_);

	for (uint32_t i = 0; i < sphereModel_->GetMaterialCount(); ++i) {
		sphereModel_->GetMaterialData(i)->uvTransform = uvTransformMatrixModel;
	}
}

// ════════════════════════════════════════════════════════════════════
// このシーンにしか無いものを描く
//   パイプラインとシーン共通の定数は Renderer が設定済み
//   全オブジェクトとパーティクルも Renderer が描き終えている
//
//   引数名を書かないのは、camera を使わないため
//     スプライトは自前の平行投影行列を持っていて、3Dのカメラを見ない
//     名前を書かずに型だけ残せば「使っていない」と明示でき、警告も出ない
// ════════════════════════════════════════════════════════════════════
void GameScene::Draw(const CameraData&) {
}

// ════════════════════════════════════════════════════════════════════
// このゲーム固有のパネル
//   エディタが枠を持っているので、受け取って各パネルへ配る
// ════════════════════════════════════════════════════════════════════
void GameScene::DrawPanels(Editor& editor) {

	DrawSettingsPanel(editor);
	DrawDebugPanel(editor);
}

// ════════════════════════════════════════════════════════════════════
// 設定パネル（このゲーム固有）
//   枠はエディタから借りて、中身だけ書く
// ════════════════════════════════════════════════════════════════════
void GameScene::DrawSettingsPanel(Editor& editor) {
#ifdef USE_IMGUI

	if (editor.BeginPanel(EditorPanel::Settings)) {

		// ───── ゲームカメラ ─────
		Vector3 cameraTranslate = camera_.GetTranslate();
		if (ImGui::DragFloat3("camera translate", &cameraTranslate.x, 0.01f)) {
			camera_.SetTranslate(cameraTranslate);
		}
		Vector3 cameraRotate = camera_.GetRotate();
		if (ImGui::DragFloat3("camera rotate", &cameraRotate.x, 0.01f)) {
			camera_.SetRotate(cameraRotate);
		}
		ImGui::Separator();

		// ───── モデルの UV（Model 共有データなので詳細ではなくここ） ─────
		ImGui::DragFloat2("ModelUVTranslate", &uvTransformModel_.translate.x, 0.01f, -10.0f, 10.0f);
		ImGui::DragFloat2("ModelUVScale", &uvTransformModel_.scale.x, 0.01f, -10.0f, 10.0f);
		ImGui::SliderAngle("ModelUVRotate", &uvTransformModel_.rotate);
	}
	editor.EndPanel();

#endif
}

// ════════════════════════════════════════════════════════════════════
// デバッグパネル（このゲーム固有）
// ════════════════════════════════════════════════════════════════════
void GameScene::DrawDebugPanel(Editor& editor) {
#ifdef USE_IMGUI

	if (editor.BeginPanel(EditorPanel::Debug)) {

		// ───── 時間 ─────
		ImGui::Text("dt       : %.4f s", context_.gameTime->GetUnscaledDeltaTime());
		ImGui::Text("game dt  : %.4f s", context_.gameTime->GetDeltaTime());
		ImGui::Text("paused   : %s%s",
			context_.gameTime->IsPaused() ? "YES" : "no",
			context_.gameTime->IsStepping() ? " (step)" : "");
		ImGui::Separator();

		// ───── 統計 ─────
		ImGui::Text("Lines    : %u", context_.primitiveDrawer->GetLineCount());
		ImGui::Text("Models   : %u   Textures : %u",
			context_.modelManager->GetModelCount(),
			context_.textureManager->GetTextureCount());
		ImGui::Separator();

		// ───── ビューと編集カメラ ─────
		const DebugCamera& debugCamera = editor.GetDebugCamera();

		ImGui::Text("view     : %s",
			editor.GetViewMode() == ViewMode::Edit ? "編集" : "ゲーム");
		ImGui::Text("hovered  : %s", editor.IsViewHovered() ? "YES" : "no");
		ImGui::Text("cam input: %s", debugCamera.IsInputEnabled() ? "ENABLED" : "disabled");
		ImGui::Separator();

		//   同じ getter を3回呼ばず、参照を1つ取って使う
		const Vector3& cameraPosition = debugCamera.GetWorldPosition();
		const Vector3& cameraTarget = debugCamera.GetTarget();

		ImGui::Text("pos      : %.2f, %.2f, %.2f",
			cameraPosition.x, cameraPosition.y, cameraPosition.z);
		ImGui::Text("target   : %.2f, %.2f, %.2f",
			cameraTarget.x, cameraTarget.y, cameraTarget.z);
		ImGui::Text("dist     : %.2f", debugCamera.GetDistance());
		ImGui::Separator();

		// ───── 生の入力 ─────
		ImGui::Text("mouse    : %.0f, %.0f   wheel %.1f",
			context_.input->GetMouseMove().x, context_.input->GetMouseMove().y,
			context_.input->GetMouseWheel());

		//   パッドの確認。あとで消す
		const Input& input = *context_.input;
		ImGui::Text("pad      : %s", input.IsPadConnected() ? "connected" : "none");

		const Vector2 stick = input.GetLeftStick();
		ImGui::Text("stick    : %.2f, %.2f", stick.x, stick.y);

		const Vector2 move = context_.inputActions->GetMoveAxis();
		ImGui::Text("move     : %.2f, %.2f", move.x, move.y);
	}
	editor.EndPanel();

#endif
}

