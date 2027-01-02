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
#include "CameraComponent.h"
#include "LightComponent.h"
#include "MeshRenderer.h"
#include "ParticleEmitter.h"
#include "Rotator.h"
#include "LifecycleProbe.h"
#include "PlayerMover.h"
#include "GravityBody.h"
#include "BoxCollider.h"
#include "CameraFollow.h"
#include "Coin.h"
#include "Respawn.h"
#include "SceneNames.h"
#include "TriggerEvent.h"
#include <cmath>        // std::sin


#include "externals/nlohmann/json.hpp"

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

namespace {

	// 終わってから結果画面へ移るまでの秒数
		//   すぐ切り替えると、何が起きたか分からないまま画面が変わる
	constexpr float kEndWaitTime = 1.6f;

	// ステージのファイル
	//   無ければコードで組むので、初回起動でも必ず遊べる
	constexpr const char* kStageFilePath = "Scenes/stage1.json";

}   // namespace

// ════════════════════════════════════════════════════════════════════
// 初期化
//   ここに残るのは「コードにしか書けないこと」だけ
//     ・手続きで作るモデルの登録
//     ・イベントの聞き役
//   置くものの中身は、ファイルに出した
// ════════════════════════════════════════════════════════════════════
void GameScene::OnInitialize() {

	// ════════════════════════════════════════
	// モデルを用意する
	//   読み込みより「前」でなければならない
	//     シーンファイルは "Box" という名前で参照するので、
	//     その名前で登録されていないと見つからない
	// ════════════════════════════════════════
	sphereModel_ = context_.modelManager->Create("Sphere16",
		PrimitiveModel::CreateSphere(16, "resources/uvChecker.png"));

	boxModel_ = context_.modelManager->Create("Box",
		PrimitiveModel::CreateBox(1.0f, "resources/uvChecker.png"));

	SubscribeEvents();

	// ════════════════════════════════════════
	// ステージ
	//   ファイルがあればそれを読む。無ければコードで組む
	//     clone した直後でも必ず遊べる状態にしておく
	// ════════════════════════════════════════
	if (!LoadFromFile(kStageFilePath)) {
		BuildStage();
	}

	//   どれがプレイヤーでどれがカメラかは、置いたあとに探す
	CollectSceneObjects();
}

// ════════════════════════════════════════════════════════════════════
// 初期化
//   このシーンに何を出すかを決める場所
// ════════════════════════════════════════════════════════════════════
void GameScene::BuildStage() {

	
	// ════════════════════════════════════════
	// ステージ
	//   +Z 方向へ進んでいくコース
	//   高さを少しずつ上げて、ジャンプしないと届かないようにする
	// ════════════════════════════════════════
	CreatePlatform("Start", { 0.0f, 0.0f, 0.0f }, { 8.0f, 1.0f, 8.0f });

	CreatePlatform("Step1", { 0.0f, 1.0f, 10.0f }, { 4.0f, 1.0f, 4.0f });
	CreatePlatform("Step2", { 4.0f, 2.0f, 16.0f }, { 4.0f, 1.0f, 4.0f });
	CreatePlatform("Step3", { -2.0f, 3.0f, 22.0f }, { 4.0f, 1.0f, 4.0f });

	CreatePlatform("GoalFloor", { 0.0f, 4.0f, 30.0f }, { 6.0f, 1.0f, 6.0f });

	//   壁ずりを試せるよう、スタート地点に壁を1枚
	CreatePlatform("Wall", { 5.0f, 2.0f, 2.0f }, { 1.0f, 3.0f, 8.0f });

	// ════════════════════════════════════════
	// コイン
	//   足場の上と、ジャンプの途中に置く
	//   ジャンプの頂点は踏み切りから約 1.6 上（初速8・重力20）
	//     これより高いと、どうやっても届かない
	// ════════════════════════════════════════
	CreateCoin({ 0.0f, 1.2f, 3.0f });     // スタート台の上
	CreateCoin({ 0.0f, 2.0f, 6.5f });     // 1つ目のジャンプの途中
	CreateCoin({ 0.0f, 2.2f, 10.0f });    // Step1 の上
	CreateCoin({ 2.0f, 3.0f, 13.0f });    // 2つ目のジャンプの途中
	CreateCoin({ 4.0f, 3.2f, 16.0f });    // Step2 の上
	CreateCoin({ 1.0f, 4.0f, 19.0f });    // 3つ目のジャンプの途中
	CreateCoin({ -2.0f, 4.2f, 22.0f });   // Step3 の上
	CreateCoin({ 0.0f, 5.2f, 30.0f });    // ゴール台の上

	// ════════════════════════════════════════
	// ゴール
	//   コインと同じトリガー。違うのは「消えない」ことだけ
	// ════════════════════════════════════════
	CreateGoal({ 0.0f, 5.5f, 31.5f }, { 2.0f, 2.0f, 2.0f });

	// ════════════════════════════════════════
	// プレイヤー
	//   「箱を作る → 位置 → 見た目 → 機能」の手順は、他と同じ
	// ════════════════════════════════════════
	//   開始位置は、戻る場所としても使うので1箇所で決める
	const Vector3 kPlayerStart{ 0.0f, 2.0f, 0.0f };

	GameObject* player = CreateGameObject("Player");
	player->GetTransform().translate = kPlayerStart;

	player->AddComponent<MeshRenderer>(sphereModel_);
	player->AddComponent<PlayerMover>();
	player->AddComponent<GravityBody>();

	BoxCollider* playerCollider = player->AddComponent<BoxCollider>();
	playerCollider->SetLayer(CollisionLayer::kPlayer);

	//   落ちたらここへ戻す
	Respawn* respawn = player->AddComponent<Respawn>();
	respawn->SetRespawnPosition(kPlayerStart);
	respawn->SetFallThreshold(-10.0f);

	respawn->SetEventName("PlayerFell");

	// ════════════════════════════════════════
	// カメラ
	//   プレイヤーを追いかける
	//   相手は ID で指すので、作ったあとに渡す
	// ════════════════════════════════════════
	GameObject* camera = CreateGameObject("MainCamera");

	//   追従を先に付ける
	//     コンポーネントは付けた順に呼ばれる
	//     「カメラを動かす」→「その位置から行列を作る」の順にしたい
	CameraFollow* follow = camera->AddComponent<CameraFollow>();
	follow->SetTargetId(player->GetId());


	camera->AddComponent<CameraComponent>();

	// ════════════════════════════════════════
	// 明かり
	//   +Z を下に向けるので X 軸まわりに 90度
	// ════════════════════════════════════════
	GameObject* sunObject = CreateGameObject("Sun");
	sunObject->GetTransform().rotate =
		MakeRotateAxisAngleQuaternion({ 1.0f, 0.0f, 0.0f }, kPi / 2.0f);
	sunObject->AddComponent<DirectionalLightComponent>();
}

// ════════════════════════════════════════════════════════════════════
// 足場を1つ置く
//   当たり判定の大きさは、コライダーが Transform のスケールを掛けてくれる
//   なので、ここでスケールを入れるだけで箱の大きさも合う
// ════════════════════════════════════════════════════════════════════
GameObject* GameScene::CreatePlatform(const std::string& name,
	const Vector3& position, const Vector3& size) {

	GameObject* platform = CreateGameObject(name);

	platform->GetTransform().translate = position;
	platform->GetTransform().scale = size;

	platform->AddComponent<MeshRenderer>(boxModel_);

	BoxCollider* collider = platform->AddComponent<BoxCollider>();

	//   押されて動かれては困るので、動かない側にする
	collider->SetStatic(true);
	collider->SetLayer(CollisionLayer::kWall);

	return platform;
}

// ════════════════════════════════════════════════════════════════════
// コインを1枚置く
//   トリガーなので、ぶつからずにすり抜ける
//   当たる相手をプレイヤーだけに絞るので、Coin 側は相手を調べなくてよい
// ════════════════════════════════════════════════════════════════════
GameObject* GameScene::CreateCoin(const Vector3& position) {

	GameObject* coin = CreateGameObject("Coin");

	coin->GetTransform().translate = position;
	coin->GetTransform().scale = { 0.6f, 0.6f, 0.6f };

	coin->AddComponent<MeshRenderer>(sphereModel_);

	//   回転は既存のコンポーネントに任せる。毎秒3ラジアン
	coin->AddComponent<Rotator>(Vector3{ 0.0f, 3.0f, 0.0f });

	BoxCollider* collider = coin->AddComponent<BoxCollider>();

	collider->SetTrigger(true);   // すり抜ける
	collider->SetStatic(true);    // 押されて動かない
	collider->SetLayer(CollisionLayer::kPickup);

	//   プレイヤー以外とは組にもしない
	collider->SetCollisionMask(CollisionLayer::ToBit(CollisionLayer::kPlayer));

	//   名前は既定の "CoinCollected" のままで足りるので、設定は不要
	coin->AddComponent<Coin>();

	return coin;
}

// ════════════════════════════════════════════════════════════════════
// ゴールを置く
//   コインとの違いは「消えない」ことと「点数が無い」ことだけ
// ════════════════════════════════════════════════════════════════════
GameObject* GameScene::CreateGoal(const Vector3& position, const Vector3& size) {

	GameObject* goal = CreateGameObject("Goal");

	goal->GetTransform().translate = position;
	goal->GetTransform().scale = size;

	goal->AddComponent<MeshRenderer>(boxModel_);

	BoxCollider* collider = goal->AddComponent<BoxCollider>();

	collider->SetTrigger(true);
	collider->SetStatic(true);
	collider->SetLayer(CollisionLayer::kTrigger);
	collider->SetCollisionMask(CollisionLayer::ToBit(CollisionLayer::kPlayer));

	TriggerEvent* trigger = goal->AddComponent<TriggerEvent>();
	trigger->SetEventName("GoalReached");

	return goal;
}

// ════════════════════════════════════════════════════════════════════
// 掲示板に聞き役を登録する
//   このシーンが「何に反応するか」の一覧になる
//
//   戻り値（解除用の番号）を捨てている理由
//     掲示板はこのシーンの持ち物なので、シーンが消えれば一緒に消える
//     解除漏れが起きようがない
//     コンポーネントが登録する場合は、OnDestroy で解除する必要がある
// ════════════════════════════════════════════════════════════════════
void GameScene::SubscribeEvents() {

	EventBus& events = GetEvents();

	//   コインを拾った。点数はイベントが運んでくる
	events.Subscribe("CoinCollected", [this](const GameEvent& event) {
		score_ += event.value;
		++coinsCollected_;
		});

	//   ゴールに触れた。付随する数は使わないので、引数に名前を書かない
	events.Subscribe("GoalReached", [this](const GameEvent&) {
		OnGoalReached();
		});

	//   落ちて戻された
	events.Subscribe("PlayerFell", [this](const GameEvent&) {
		OnPlayerFell();
		});
}

// ════════════════════════════════════════════════════════════════════
// 置かれているものの中から、よく使うものを探し出す
//   ファイルから読んだ場合、コード側はどれが何か知らない
//   コードで組んだ場合も同じ道を通るので、処理が1本で済む
//
//   見分け方が2通りあるのは、性質が違うため
//     プレイヤーとカメラ … 1個しかない特別なもの → 名前で探す
//     コイン             … 何個でもある → 付いているコンポーネントで数える
// ════════════════════════════════════════════════════════════════════
void GameScene::CollectSceneObjects() {

	// ───── プレイヤー ─────
	player_ = FindByName("Player");

	// ───── 追従カメラ ─────
	//   カメラのオブジェクトがあっても、追従が付いていないことはある
	GameObject* camera = FindByName("MainCamera");

	cameraFollow_ = (camera != nullptr)
		? camera->GetComponent<CameraFollow>()
		: nullptr;

	// ───── コインの数 ─────
	//   ファイルで増やされても、コードを触らずに合うようにする
	coinsTotal_ = 0;

	for (const std::unique_ptr<GameObject>& gameObject : gameObjects_) {

		if (gameObject->GetComponent<Coin>() != nullptr) {
			++coinsTotal_;
		}
	}
}


// ════════════════════════════════════════════════════════════════════
// プレイヤーが落ちたとき
//   ここに来た時点で、位置と速度はもう戻っている（Respawn が先に済ませる）
// ════════════════════════════════════════════════════════════════════
void GameScene::OnPlayerFell() {

	--lives_;

	// ────────────────────────────────────────────────────────────────
	// カメラを一気に追いつかせる
	//   補間したままだと、落ちた位置からスタート地点まで、
	//   ステージを突き抜けて1秒かけて飛んでいく
	// ────────────────────────────────────────────────────────────────
	if (cameraFollow_ != nullptr) {
		cameraFollow_->SnapToTarget();
	}

	if (lives_ > 0) {
		return;
	}

	//   マイナスを表示したくないので、ここで止める
	lives_ = 0;

	FinishGame(false);
}

// ════════════════════════════════════════════════════════════════════
// ゴールに触れたとき
//   残りの残機を点数に変える
//   慎重に進んだことへの見返りが無いと、残機を使い切る遊び方が得になる
// ════════════════════════════════════════════════════════════════════
void GameScene::OnGoalReached() {

	score_ += lives_ * 500;

	FinishGame(true);
}

// ════════════════════════════════════════════════════════════════════
// 遊びを終わらせる
//   オブジェクトは消さない。動く部品を止めるだけ
//     消すと、結果画面へ移るまでの間に絵が崩れる
//
//   クリアも力尽きたときも、止めるものは同じ
//     違うのは結果画面の見出しだけなので、分けずに引数で持つ
// ════════════════════════════════════════════════════════════════════
void GameScene::FinishGame(bool cleared) {

	//   すでに終わっていれば何もしない
	//     ゴールした同じフレームに落ちる、といった重なりを防ぐ
	if (isFinished_) {
		return;
	}

	isFinished_ = true;
	isCleared_ = cleared;

	if (player_ == nullptr) {
		return;
	}

	//   操作と落下を止める
	//     コンポーネントを無効にすると Update が飛ばされる
	if (PlayerMover* mover = player_->GetComponent<PlayerMover>()) {
		mover->SetEnabled(false);
	}

	if (GravityBody* body = player_->GetComponent<GravityBody>()) {
		body->SetEnabled(false);
	}
}

// ════════════════════════════════════════════════════════════════════
// ゲームのロジックと HUD
//   UIDrawer に積むだけで、実際に描くのは Renderer
//   毎フレーム積み直すので、消す処理は要らない
// ════════════════════════════════════════════════════════════════════
void GameScene::OnUpdate() {


	UIDrawer& ui = *context_.uiDrawer;
	const Vector2 screen = ui.GetScreenSize();

	const float deltaTime = context_.gameTime->GetDeltaTime();

	//   終わったら、遊んだ時間は止めて、待ち時間のほうを進める
	if (isFinished_) {
		endTimer_ += deltaTime;
	} else {
		playTime_ += deltaTime;
	}

	// ───── スコア（左上） ─────
	ui.DrawString(L"SCORE", { 32.0f, 24.0f }, 20.0f,
		{ 0.7f, 0.75f, 0.8f, 1.0f });

	//   桁数を固定する。増減のたびに数字が横に動くと読みにくい
	ui.DrawString(std::format("{:06d}", score_), { 32.0f, 48.0f }, 40.0f,
		{ 1.0f, 0.95f, 0.5f, 1.0f });

	// ───── コインの残り（右上） ─────
	ui.DrawString(std::format("COIN  {} / {}", coinsCollected_, coinsTotal_),
		{ screen.x - 32.0f, 32.0f }, 24.0f,
		{ 1.0f, 1.0f, 1.0f, 1.0f }, TextAlign::Right);

	// ───── 残機（右上、コインの下） ─────
	//   減ったことに気づけるよう、残り1つだけ色を変える
	const Vector4 lifeColor = (lives_ <= 1)
		? Vector4{ 1.0f, 0.4f, 0.4f, 1.0f }
	: Vector4{ 1.0f, 1.0f, 1.0f, 1.0f };

	ui.DrawString(std::format("LIFE  {}", lives_),
		{ screen.x - 32.0f, 64.0f }, 24.0f, lifeColor, TextAlign::Right);

	// ───── 経過時間（右上、残機の下） ─────
	ui.DrawString(std::format("TIME  {:.1f}", playTime_),
		{ screen.x - 32.0f, 96.0f }, 24.0f,
		{ 0.8f, 0.8f, 0.8f, 1.0f }, TextAlign::Right);

	// ════════════════════════════════════════
	// まだ遊んでいる間
	// ════════════════════════════════════════
	if (!isFinished_) {

		ui.DrawString(L"WASD / スティックで移動　スペース / Aでジャンプ",
			{ screen.x * 0.5f, screen.y - 40.0f }, 20.0f,
			{ 0.8f, 0.8f, 0.8f, 1.0f }, TextAlign::Center);

		return;
	}

	// ════════════════════════════════════════
	// 終わったあと
	//   しばらく見せてから結果画面へ
	// ════════════════════════════════════════
	ui.DrawString(isCleared_ ? L"STAGE CLEAR" : L"GAME OVER",
		{ screen.x * 0.5f, screen.y * 0.5f - 40.0f }, 64.0f,
		isCleared_
		? Vector4{ 1.0f, 0.9f, 0.4f, 1.0f }
		: Vector4{ 1.0f, 0.3f, 0.3f, 1.0f },
		TextAlign::Center);

	//   予約するだけなので、切り替わるまで毎フレーム通る
	//     後から来た予約が前のを上書きするので、重ならない
	if (endTimer_ >= kEndWaitTime) {

		//   結果を JSON の文字列に詰めて渡す
		//     ResultScene のクラスを知らなくて済む
		Json params;
		params["score"] = score_;
		params["coinsCollected"] = coinsCollected_;
		params["coinsTotal"] = coinsTotal_;
		params["playTime"] = playTime_;
		params["isCleared"] = isCleared_;

		ChangeScene(SceneName::kResult, params.dump());
	}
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

