#include "GameScene.h"

#include "DirectXCommon.h"
#include "Editor.h"
#include "GameTime.h"
#include "Input.h"
#include "Model.h"
#include "ModelManager.h"
#include "Object3dPipeline.h"
#include "PrimitiveDrawer.h"
#include "PrimitiveModel.h"
#include "Quaternion.h"
#include "TextureManager.h"
#include "WinApp.h"
// コンポーネントファイル
#include "LightComponent.h"
#include "MeshRenderer.h"
#include "ParticleEmitter.h"
#include "Rotator.h"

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
	sphereModel_ = context_.modelManager->Create("Sphere16",  // このモデル変数ローカル変数でいいかも
		PrimitiveModel::CreateSphere(16, "resources/uvChecker.png"));

	suzanneModel_ = context_.modelManager->Load("resources/suzanne.obj");

	// ════════════════════════════════════════
	// オブジェクトを配置する
	//   「箱を作る → 位置を決める → 機能を足す」の3手順
	// ════════════════════════════════════════
	sphereObject_ = CreateGameObject("Sphere1");
	sphereObject_->GetTransform().translate = { 0.0f, 0.0f, 0.0f };
	sphereObject_->AddComponent<MeshRenderer>(sphereModel_);
	sphereObject_->AddComponent<Rotator>();

	sphereObject_ = CreateGameObject("Sphere2");
	sphereObject_->GetTransform().translate = { 0.0f, 3.0f, 0.0f };
	sphereObject_->AddComponent<MeshRenderer>(sphereModel_);

	// ════════════════════════════════════════
	// パーティクル
	//   他のオブジェクトと同じ3手順：箱を作る → 位置を決める → 機能を足す
	// ════════════════════════════════════════
	GameObject* testParticle = CreateGameObject("testParticle");
	testParticle->GetTransform().translate = { 0.0f, 5.0f, 0.0f };
	testParticle->AddComponent<ParticleEmitter>();

	// ════════════════════════════════════════
	// スプライト
	// ════════════════════════════════════════
	uint32_t uvCheckerTextureIndex =
		context_.textureManager->Load("resources/uvChecker.png");

	sprite_.Initialize(context_.dxCommon, context_.textureManager,
		uvCheckerTextureIndex, { 640.0f, 360.0f }, context_.winApp->GetClientSize());

	// ════════════════════════════════════════
	// カメラの位置の定数バッファ（鏡面反射用。シーンに1つ）
	//   中身は毎フレーム DrawScene で書き換える
	// ════════════════════════════════════════
	cameraResource_ = context_.dxCommon->CreateBufferResource(sizeof(CameraForGPU));
	cameraResource_->Map(0, nullptr, reinterpret_cast<void**>(&cameraData_));

	cameraData_->worldPosition = Vector3{ 0.0f, 0.0f, 0.0f };


	// ════════════════════════════════════════
	// ライトの個数を伝える定数バッファ
	// ════════════════════════════════════════
	lightCountResource_ = context_.dxCommon->CreateBufferResource(sizeof(LightCount));
	lightCountResource_->Map(0, nullptr, reinterpret_cast<void**>(&lightCountData_));

	// ════════════════════════════════════════
	// 平行光源の定数バッファ（シーンに1つ。モデルとスプライトで共通）
	// ════════════════════════════════════════
	directionalLightResource_ = context_.dxCommon->CreateBufferResource(
		sizeof(DirectionalLight) * kMaxDirectionalLights);
	directionalLightResource_->Map(0, nullptr,
		reinterpret_cast<void**>(&directionalLightData_));

	// ════════════════════════════════════════
	// 点光源の定数バッファ
 	// ════════════════════════════════════════
	pointLightResource_ = context_.dxCommon->CreateBufferResource(sizeof(PointLight) * kMaxPointLights);
	pointLightResource_->Map(0, nullptr, reinterpret_cast<void**>(&pointLightData_));


	// ════════════════════════════════════════
	//   スポットライトの定数バッファ
	// ════════════════════════════════════════
	spotLightResource_ = context_.dxCommon->CreateBufferResource(sizeof(SpotLight) * kMaxSpotLights);
	spotLightResource_->Map(0, nullptr, reinterpret_cast<void**>(&spotLightData_));

	// ════════════════════════════════════════
	// ライトを「オブジェクト」として置く
	//   他のオブジェクトと同じ3手順：箱を作る → 位置と向きを決める → 機能を足す
	// ════════════════════════════════════════

	//   太陽（真上から下へ）。+Z を下に向けるので X 軸まわりに 90度
	GameObject* sunObject = CreateGameObject("Sun");
	sunObject->GetTransform().translate = { 0.0f, 5.0f, 0.0f };
	sunObject->GetTransform().rotate =
		MakeRotateAxisAngleQuaternion({ 1.0f, 0.0f, 0.0f }, kPi / 2.0f);
	sunObject->AddComponent<DirectionalLightComponent>();

	//   点光源
	GameObject* lampObject = CreateGameObject("Lamp");
	lampObject->GetTransform().translate = { 0.0f, 2.0f, 0.0f };
	lampObject->AddComponent<PointLightComponent>();

	//   スポットライト。真下を向かせると床に円が落ちて見やすい
	GameObject* spotObject = CreateGameObject("Spot");
	spotObject->GetTransform().translate = { 0.0f, 4.0f, 0.0f };
	spotObject->GetTransform().rotate =
		MakeRotateAxisAngleQuaternion({ 1.0f, 0.0f, 0.0f }, kPi / 2.0f);
	spotObject->AddComponent<SpotLightComponent>();
}


// ════════════════════════════════════════════════════════════════════
// 更新
//   値を変えるだけ。描画コマンドは積まない
// ════════════════════════════════════════════════════════════════════
void GameScene::OnLateUpdate() {

	//   カメラの更新と全オブジェクトの更新は Scene::Update が済ませている
	//   ここに来た時点で、オブジェクトの位置は今フレームの最終値になっている

	// ════════════════════════════════════════
	// ① ライトを集めて定数バッファに詰める
	//    OnUpdate（オブジェクトの更新より前）に書くと位置が1フレーム古くなる
	// ════════════════════════════════════════
	CollectLights();

	// ════════════════════════════════════════
	// ② UVTransform を反映する
	// ════════════════════════════════════════
	const Matrix4x4 uvTransformMatrixModel = MakeUVMatrix(uvTransformModel_);

	for (uint32_t i = 0; i < sphereModel_->GetMaterialCount(); ++i) {
		sphereModel_->GetMaterialData(i)->uvTransform = uvTransformMatrixModel;
	}

	const Matrix4x4 uvTransformMatrixSprite = MakeUVMatrix(uvTransformSprite_);

	sprite_.GetMaterialData()->uvTransform = uvTransformMatrixSprite;
}

// ════════════════════════════════════════════════════════════════════
// シーンの中身を描く
//   描画先と線の描画は Framework::Run が済ませている
//   ここでは値を変えない
// ════════════════════════════════════════════════════════════════════
void GameScene::Draw(const CameraData& camera) {

	// ① 3D用パイプラインに設定する
	context_.object3dPipeline->SetPipeline();
	// シーン共通の定数（ライト・カメラ）をルートに設定する（PS b1 / PS b2 ｜　パイプラインをセットするたびにこの設定を行う）
	SetSceneConstants(camera);

	// ② 全オブジェクト
	DrawObjects(camera);

	// ④ パーティクル（専用パス）
	/*
	パーティクルは別のパイプラインを使うので、③のループの中では描けない。
	③の途中でパイプラインを切り替えると、後続の MeshRenderer が壊れる
	*/

	//	入れ物はループの外で1つ作って使い回す
	//	中で作ると、オブジェクトの数だけメモリ確保が起きる
	std::vector<ParticleEmitter*> emitters;

	for (const std::unique_ptr<GameObject>& gameObject : gameObjects_) {
		//   親が止まっていれば、子のパーティクルも描かない
		if (!gameObject->IsActiveInHierarchy()) {
			continue;
		}

		//  ParticleEmitter を持つオブジェクトだけ、別ループで描く
		gameObject->GetComponents<ParticleEmitter>(emitters);
		
		//   1つも持っていないオブジェクトはスキップ
		for (ParticleEmitter* emitter : emitters) {

			if (!emitter->IsEnabled()) {
				continue;
			}

			emitter->DrawParticles(camera);
		}
	}

	// ④ スプライトは Object3d のパイプラインを使うので、戻してから描く
	context_.object3dPipeline->SetPipeline();
	SetSceneConstants(camera);

	// ⑤ スプライト
	sprite_.Draw();
}

// ════════════════════════════════════════════════════════════════════
// シーン共通の定数をルートに設定する
//   ルートシグネチャを設定し直すと、それまでの引数は全部無効になる
//     SetPipeline() を呼ぶたびに、この関数も呼び直す必要がある
// ════════════════════════════════════════════════════════════════════
void GameScene::SetSceneConstants(const CameraData& camera) {

	ID3D12GraphicsCommandList* commandList = context_.dxCommon->GetCommandList().Get();

	// カメラの位置を GPU へ送る（鏡面反射の視線計算に使う）
	cameraData_->worldPosition = camera.worldPosition;

	// --- CBV として渡す ----------------------------
	
	// ＜ライトの個数の定数バッファ＞アドレスをルート番号にセット
	commandList->SetGraphicsRootConstantBufferView(
		Object3dPipeline::kRootParameterLightCount,
		lightCountResource_->GetGPUVirtualAddress());

	// ＜カメラの位置（world座標）の定数バッファ＞アドレスをルート番号にセット　（ 主に鏡面反射用 ）
	commandList->SetGraphicsRootConstantBufferView(
		Object3dPipeline::kRootParameterCamera,
		cameraResource_->GetGPUVirtualAddress());

	// --- StructuredBuffer (配列） なので SRV として渡す ----------------------------

	// ＜平行光源の定数バッファ＞アドレスをルート番号にセット
	commandList->SetGraphicsRootShaderResourceView(
		Object3dPipeline::kRootParameterDirectionalLights,
		directionalLightResource_->GetGPUVirtualAddress());

	// ＜点光源の定数バッファ＞アドレスをルート番号にセット
	commandList->SetGraphicsRootShaderResourceView(
		Object3dPipeline::kRootParameterPointLights,
		pointLightResource_->GetGPUVirtualAddress());

	// ＜スポットライトの定数バッファ＞アドレスをルート番号にセット
	commandList->SetGraphicsRootShaderResourceView(
		Object3dPipeline::kRootParameterSpotLights,
		spotLightResource_->GetGPUVirtualAddress());
}

// ════════════════════════════════════════════════════════════════════
// シーン内のライトを集めて定数バッファに詰める
//   シェーダのスロットは種類ごとに1つなので、見つかった最後の1つを使う
//   1つも無ければ intensity = 0 で消灯する
// ════════════════════════════════════════════════════════════════════
void GameScene::CollectLights() {

	//   既定値のリセットは不要になった
	//     「使わない枠」は個数で切るので、中身がゴミでも読まれない
	uint32_t directionalCount = 0;
	uint32_t pointCount = 0;
	uint32_t spotCount = 0;

	for (const std::unique_ptr<GameObject>& gameObject : gameObjects_) {

		//   親が止まっていれば、そのライトも消える
		if (!gameObject->IsActiveInHierarchy()) {
			continue;
		}


		//   平行光源
		DirectionalLightComponent* directional =
			gameObject->GetComponent<DirectionalLightComponent>();
		if (directional != nullptr && directional->IsEnabled()
			&& directionalCount < kMaxDirectionalLights) {
			directionalLightData_[directionalCount] = directional->MakeGpuData();
			++directionalCount;
		}

		//   点光源
		PointLightComponent* point = gameObject->GetComponent<PointLightComponent>();
		if (point != nullptr && point->IsEnabled()
			&& pointCount < kMaxPointLights) {
			pointLightData_[pointCount] = point->MakeGpuData();
			++pointCount;
		}

		//   スポットライト
		SpotLightComponent* spot = gameObject->GetComponent<SpotLightComponent>();
		if (spot != nullptr && spot->IsEnabled()
			&& spotCount < kMaxSpotLights) {
			spotLightData_[spotCount] = spot->MakeGpuData();
			++spotCount;
		}
	}

	// 詰め終わってから個数を書く
	lightCountData_->directionalCount = directionalCount;
	lightCountData_->pointCount = pointCount;
	lightCountData_->spotCount = spotCount;
	lightCountData_->padding = 0;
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
		ImGui::Separator();


		// ───── スプライト ─────
		Vector2 spritePosition = sprite_.GetPosition();
		if (ImGui::DragFloat2("sprite position", &spritePosition.x, 1.0f)) {
			sprite_.SetPosition(spritePosition);
		}
		float spriteRotation = sprite_.GetRotation();
		if (ImGui::SliderAngle("sprite rotate", &spriteRotation)) {
			sprite_.SetRotation(spriteRotation);
		}
		Vector2 spriteAnchor = sprite_.GetAnchorPoint();
		if (ImGui::DragFloat2("sprite anchor", &spriteAnchor.x, 0.01f, 0.0f, 1.0f)) {
			sprite_.SetAnchorPoint(spriteAnchor);
		}

		ImGui::DragFloat2("SpriteUVTranslate", &uvTransformSprite_.translate.x, 0.01f, -10.0f, 10.0f);
		ImGui::DragFloat2("SpriteUVScale", &uvTransformSprite_.scale.x, 0.01f, -10.0f, 10.0f);
		ImGui::SliderAngle("SpriteUVRotate", &uvTransformSprite_.rotate);

		// ───── テクスチャの切り出し（ピクセル指定） ─────
		ImGui::Separator();
		const Vector2 textureResolution = sprite_.GetTextureResolution();
		ImGui::TextDisabled("切り出し（元画像 %.0f x %.0f）",
			textureResolution.x, textureResolution.y);

		Vector2 rectLeftTop = sprite_.GetTextureRectLeftTop();
		Vector2 rectSize = sprite_.GetTextureRectSize();

		//   どちらを動かしても反映したいので、|| ではなく | で両方評価する
		//   || だと左の DragFloat2 が true のとき右が描かれなくなる
		bool rectChanged = false;
		rectChanged |= ImGui::DragFloat2("切り出し 左上", &rectLeftTop.x, 1.0f, 0.0f, 0.0f, "%.0f");
		rectChanged |= ImGui::DragFloat2("切り出し サイズ", &rectSize.x, 1.0f, 0.0f, 0.0f, "%.0f");

		if (rectChanged) {
			sprite_.SetTextureRect(rectLeftTop, rectSize);
		}

		if (ImGui::Button("画像全体に戻す")) {
			sprite_.ResetTextureRect();
		}
		ImGui::SameLine();
		if (ImGui::Button("表示サイズを切り出しに合わせる")) {
			sprite_.AdjustTextureSize();
		}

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
	}
	editor.EndPanel();

#endif
}