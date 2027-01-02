#include "Framework.h"

#include <chrono>
#include <filesystem>
#include <format>
#include <string>

#include "BuiltinComponents.h"
#include "CrashHandler.h"
#include "Logger.h"
#include "RenderTexture.h"

namespace {

	// ────────────────────────────────────────────────────────────────
	// logs/年月日_時分秒.log を開く
	//   ファイル名を決めるだけの処理なので、関数に出して Initialize を短くする
	// ────────────────────────────────────────────────────────────────
	std::ofstream OpenLogFile() {

		std::filesystem::create_directory("logs");

		const std::chrono::system_clock::time_point now = std::chrono::system_clock::now();

		//   ファイル名にコンマ何秒はいらないので、削って秒にする
		const std::chrono::time_point<std::chrono::system_clock, std::chrono::seconds>
			nowSeconds = std::chrono::time_point_cast<std::chrono::seconds>(now);

		//   日本時間（PC の設定時間）に変換
		const std::chrono::zoned_time localTime{ std::chrono::current_zone(), nowSeconds };

		return std::ofstream(
			"logs/" + std::format("{:%Y%m%d_%H%M%S}", localTime) + ".log");
	}

}   // namespace

// ════════════════════════════════════════════════════════════════════
// 起動から終了まで
//   この関数だけが「順番」を知っている
// ════════════════════════════════════════════════════════════════════
void Framework::Run() {

	Initialize();

	// ────────────────────────────────────────────────────────────────
	// 派生が SetScene() を呼び忘れていないか確かめる
	//   assert では Release で消えてしまい、ループの中で nullptr を踏む
	//   ここで必ず止めて、原因をログに残す
	// ────────────────────────────────────────────────────────────────
	if (scene_ == nullptr) {
		Log(logStream_, "Scene が設定されていません。Initialize() で SetScene() を呼んでください\n");
		Finalize();
		return;
	}

	while (true) {

		// ① ウィンドウのメッセージ・時間・入力。ここで終了が決まる
		if (ProcessFrameStart()) {
			break;
		}

		// ② ImGui のフレーム開始 → 更新 → 内部コマンドの生成
			//    Begin と End は必ず対で呼ぶ。間で抜けてはいけない
		imGuiManager_.Begin();

		//    ②-a エディタ
		//         ドックスペースの発行が、どのパネルより前でなければならない
		editor_.Update();

		//    ②-b ゲームの更新。ここでは ImGui を触らない
		scene_->Update();

		//    ②-c オブジェクト一覧と詳細。エディタがシーンに訊いて描く
		editor_.DrawObjectPanels();

		//    ②-d 入力の割り当て設定。エンジンの備品なので、ここで描く
		inputActions_.DrawSettingsWindow();

		//    ②-e シーン固有のパネル。枠を貸すためにエディタを渡す
		scene_->DrawPanels(editor_);

		imGuiManager_.End();

		// ③ 描画
		dxCommon_.PreDraw();

		//   描く順番は Renderer が持っている
		//    何があるかはシーンが、どこに・どのカメラで描くかはエディタが答える
		// 
		//  要約＞現在選択されているオフスクリーン側のテクスチャに描画処理（内部で描画先をRenderTextureに切り替えている）
		RenderTexture& presented = renderer_.Render(*scene_, editor_);

		// ────────────────────────────────────────────────────────
		//    ImGui が無いビルドでは、画面へ出す経路がここしかない
		//      ImGui があるときは ImGui::Image がパネルに貼ってくれる
		//    コピーは RTV を張る前に済ませる（バリアが絡むため）
		// ────────────────────────────────────────────────────────
		if (!ImGuiManager::IsEnabled()) {

			//   Renderer が描いた先を、そのままコピー元にする
			presented.TransitionToCopySource();   // COPY_SOURCE（コピー元）にする
			dxCommon_.CopyToBackBuffer(presented.GetColorResource());

			//   COPY_SOURCE のままだと、次に SRV として読む人がエラーになる
			presented.PostDraw();
		}

		// 描画先をスワップチェーンに戻して ImGui を描く
		dxCommon_.SetSwapChainRenderTarget();
		// 完成されたRenderTextureとその他パネルをバックバッファに描画する--------------------------------------------------------------	 ＞ReleaseビルドではImGuiが無効化されているので、バックバッファの画面に直接描画する形が上のコピー処理。
																				
		imGuiManager_.Draw();

		dxCommon_.PostDraw(); // 実際に描画命令をGPUに送り、バックバッファを画面に表示する。

		// ────────────────────────────────────────────────────────
		// ⑤ 切り替えの予約があれば、ここで差し替える
		//   描画まで全部終わったこの位置なら、scene_ を見ている人がいない
		//     途中で差し替えると、1フレームに2つのシーンが混ざる
		//   古いシーンは SetScene の中の代入で解放される
		// ────────────────────────────────────────────────────────
		//   実体で predicted された切り替え（エディタやデバッグ用に残す）
		if (scene_->HasNextScene()) {
			SetScene(scene_->TakeNextScene());

		} else if (scene_->HasNextSceneName()) {

			// ────────────────────────────────────────────────
			// 名前での切り替え
			//   ここが、エンジンがゲームのシーンを知らずに済む理由
			//   引き取るのは必ず両方。片方だけ残すと次に混ざる
			// ────────────────────────────────────────────────
			const std::string sceneName = scene_->TakeNextSceneName();
			const std::string params = scene_->TakeNextSceneParams();

			std::unique_ptr<Scene> next = (sceneFactory_ != nullptr)
				? sceneFactory_->CreateScene(sceneName)
				: nullptr;

			if (next != nullptr) {
				SetScene(std::move(next), params);
			} else {
				//   落とさない。名前の打ち間違いか、工場への足し忘れ
				Log(logStream_, "シーンを作れませんでした: " + sceneName + "\n");
			}
		}
	}

	Finalize();
}

// ════════════════════════════════════════════════════════════════════
// フレームの頭の処理
//   終了判定をここに集めるのは、ImGui の Begin / End が
//   必ず対になるようにするため
//     Begin のあとで抜けると、NewFrame したまま終わって壊れる
// ════════════════════════════════════════════════════════════════════
bool Framework::ProcessFrameStart() {

	//   ウィンドウの×ボタン
	if (winApp_.ProcessMessage()) {
		return true;
	}

	gameTime_.Update();
	//   新しい状態を取る「前」に、いまの値を前フレームとして記録する
	//     Input が keyPre_ に退避するのと同じ段取り
	inputActions_.Update();
	input_.Update();

	//   ESC で終了
	//     全画面には×ボタンが無いので、これが唯一の終了手段になる
	//     ImGui の入力欄に文字を打っている最中は無視する
	//     （オブジェクト名を打っている途中で落ちると困る）
	if (input_.TriggerKey(DIK_ESCAPE) && !imGuiManager_.IsTextInputActive()) {
		return true;
	}

	//   ゲーム側からの終了要求
	return isEndRequest_;
}

// ════════════════════════════════════════════════════════════════════
// 初期化
//   順序が重要。上から順に依存している
// ════════════════════════════════════════════════════════════════════
void Framework::Initialize() {

	//   クラッシュ時にダンプを出力するよう登録する（できるだけ早い段階で）
	RegisterCrashHandler();

	logStream_ = OpenLogFile();

	winApp_.Initialize(false);   // false → 1600×900 のウィンドウ | true → ボーダレス全画面

	Log(logStream_, "hello DirectX");

	dxCommon_.Initialize(&winApp_, logStream_);
	textureManager_.Initialize(&dxCommon_);

	//   アセットの一覧。GPU を使わないので、どこで作っても構わない
	assetDatabase_.Initialize("resources", logStream_);

	modelManager_.Initialize(&dxCommon_, &textureManager_);

	object3dPipeline_.Initialize(&dxCommon_);
	particlePipeline_.Initialize(&dxCommon_);
	primitiveDrawer_.Initialize(&dxCommon_);

	input_.Initialize(winApp_.GetHInstance(), winApp_.GetHwnd());

	//   既定の割り当てを作る。デバイスの準備が済んでから
	inputActions_.Initialize(&input_);

	gameTime_.Initialize();

	//   Media Foundation と XAudio2 を起こす
	//     COM の初期化は WinApp が済ませている
	audioManager_.Initialize();

	//   コンポーネントの型を登録する
	//     GPU も何も使わないので、順番を気にせずどこで呼んでもよい
	//     増やすときは BuiltinComponents.cpp に1行足す
	RegisterBuiltinComponents(componentRegistry_);

	//   このゲームだけのコンポーネント
	//     エンジンはゲームのヘッダを知らないので、派生に任せる
	//     Initialize は通常の関数なので、派生の上書きが正しく呼ばれる
	OnRegisterComponents(componentRegistry_);

	imGuiManager_.Initialize(&winApp_, &dxCommon_);

	// ════════════════════════════════════════
	// 道具を束ねる。これを派生がシーンに渡す
	// ════════════════════════════════════════
	context_.winApp = &winApp_;
	context_.dxCommon = &dxCommon_;
	context_.textureManager = &textureManager_;
	context_.modelManager = &modelManager_;
	context_.assetDatabase = &assetDatabase_;
	context_.object3dPipeline = &object3dPipeline_;
	context_.particlePipeline = &particlePipeline_;
	context_.primitiveDrawer = &primitiveDrawer_;
	context_.input = &input_;
	context_.inputActions = &inputActions_;
	context_.gameTime = &gameTime_;
	context_.componentRegistry = &componentRegistry_;
	context_.audioManager = &audioManager_;
	context_.uiDrawer = &uiDrawer_;

	//   2D の描画受付は、道具一式と画面の大きさが揃ってから
	//     画面の大きさは、平行投影行列（ピクセル座標系）を作るのに要る
	uiDrawer_.Initialize(context_, winApp_.GetClientSize());

	//   エディタは context_ を握るので、中身が揃ってから初期化する
	//     シーンは、派生が SetScene() を呼んだときに渡される
	editor_.Initialize(context_);

	//   レンダラーもライトの定数バッファを作るので、context_ が揃ってから
	//     シーンとエディタは毎フレーム引数で受け取るので、ここでは渡さない
	renderer_.Initialize(context_);
}

// ════════════════════════════════════════════════════════════════════
// 終了処理
//   COM オブジェクトは ComPtr が「構築の逆順」で自動解放する
//   ここに Release() を書くと二重解放になるので絶対に書かないこと
//
//   ここで畳むのは、ComPtr で扱えないものだけ
//     ImGui のコンテキスト / フェンスのイベントハンドル / ウィンドウ
// ════════════════════════════════════════════════════════════════════
void Framework::Finalize() {

	//   シーンを先に畳む
	//     コンポーネントの OnDestroy が道具を使うかもしれないので、
	//     道具を畳む前に済ませておく
	//   ここで畳まないと ~Framework まで残り、
	//   dxCommon_ を終了したあとに OnDestroy が走ることになる
	scene_.reset();

	//   シーンを畳んだ後に音を止める
	//     コンポーネントの OnDestroy が音を鳴らすことがあるため
	audioManager_.Finalize();

	//   ImGui は内部で device と SRV ヒープを掴んでいるので、必ず先に終了させる
	imGuiManager_.Finalize();

	dxCommon_.Finalize();
	winApp_.Finalize();

	// ※ リソースリークチェックは leakChecker_ のデストラクタが行う
	//    ここで行うと、まだ ComPtr が解放されていないので誤検出になる
}

// ════════════════════════════════════════════════════════════════════
// シーンを設定する
//   「受け取る → 初期化する → エディタに教える」の3手順
//   どれか1つを忘れると動かないので、1つの関数に閉じ込める
// ════════════════════════════════════════════════════════════════════
void Framework::SetScene(std::unique_ptr<Scene> scene, const std::string& params) {

	//   unique_ptr を値で受けて move する
	//     呼び出し側は make_unique の戻り値をそのまま渡せる
	//     古いシーンが入っていれば、この代入で解放される
	scene_ = std::move(scene);

	//   引き継いだ値を先に渡す
	//     OnInitialize の中で使えるようにするため、初期化より前
	scene_->OnReceiveParams(params);

	//   道具一式を渡して初期化。これで camera_ も使えるようになる
	scene_->Initialize(context_);

	//   エディタに「いまこのシーンを見ている」と教える
	//     一覧もカメラも、エディタはここから辿る
	editor_.SetScene(scene_.get());
}