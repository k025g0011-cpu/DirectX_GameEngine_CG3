#pragma once

#include <fstream>
#include <memory>

#include "AbstractSceneFactory.h"
#include "AssetDatabase.h"
#include "AudioManager.h"
#include "ComponentRegistry.h"
#include "CrashHandler.h"
#include "DirectXCommon.h"
#include "Editor.h"
#include "EngineContext.h"
#include "GameTime.h"
#include "ImGuiManager.h"
#include "Input.h"
#include "ModelManager.h"
#include "Object3dPipeline.h"
#include "ParticlePipeline.h"
#include "PrimitiveDrawer.h"
#include "Renderer.h"
#include "Scene.h"
#include "TextureManager.h"
#include "UIDrawer.h"
#include "WinApp.h"
#include "InputActions.h"

// ════════════════════════════════════════════════════════════════════
// ゲームの骨格
//   エンジンの道具を全部持ち、起動 → ループ → 終了の順番を握る
//   ゲームの中身は派生クラスが書く
//
//   ── 呼ばれる順番 ──
//     Run()
//       Initialize()                        1回。派生が SetScene する
//       ┌ ウィンドウのメッセージ・入力・終了判定
//       │ ImGui のフレーム開始
//       │ Editor::Update()        ドックスペースとビュー
//       │ Scene::Update()         ゲームの更新
//       │ Editor::DrawObjectPanels()
//       │ Scene::DrawPanels()
//       │ ImGui の内部コマンド生成
//       │ PreDraw → Renderer::Render() → ImGui → PostDraw
//       └ （終了要求が来るまで繰り返す）
//       Finalize()                          1回
//
//   ── 派生の作法 ──
//     Initialize() は Framework::Initialize() を「先に」呼び、
//     そのあと SetScene() で最初のシーンを渡す
//       道具が無い状態でシーンを組み立てられないため
//     Finalize()   は Framework::Finalize()   を「最後に」呼ぶ
//       ゲームが道具を使い終わってから、道具を畳むため
//     建てるのは下から、壊すのは上から
// ════════════════════════════════════════════════════════════════════
class Framework {
public:
	// unique_ptr<Framework> で持つので仮想デストラクタは必須
	virtual ~Framework() = default;

	// コピー禁止（エンジンの道具一式を複製する意味が無い）
	Framework(const Framework&) = delete;
	Framework& operator=(const Framework&) = delete;

	/// <summary>起動から終了まで。これ1つ呼べばゲームが動く</summary>
	void Run();

protected:
	// 直接 new させない。派生クラスからだけ構築できる
	Framework() = default;

	// ────────────────────────────────────────────────────────────────
	// 派生が埋めるもの
	// ────────────────────────────────────────────────────────────────

	/// <summary>エンジンの道具を作る。派生は必ず Framework::Initialize() を先に呼ぶ</summary>
	///   そのあと SetScene() で最初のシーンを渡す
	virtual void Initialize();

	/// <summary>終了処理。派生は自分の後始末をしてから Framework::Finalize() を呼ぶ</summary>
	virtual void Finalize();

	/// <summary>このゲームだけのコンポーネントを登録する</summary>
	///   エンジンの登録が済んだ直後に、Framework が自分で呼ぶ
	///   派生は「何を登録するか」だけ書けばよく、呼ぶ場所を覚えなくてよい
	///
	///   既定は何もしない
	///     ゲーム固有のコンポーネントが無いうちは、書かなくて済む
	virtual void OnRegisterComponents(ComponentRegistry& registry) { (void)registry; }
	// ────────────────────────────────────────────────────────────────
	// 派生が使える機能
	// ────────────────────────────────────────────────────────────────

	/// <summary>エンジンの道具一式</summary>
	///   シーンへは SetScene() が自動で渡すので、派生が使う機会は少ない
	const EngineContext& GetContext() const { return context_; }

	/// <summary>最初のシーンを設定する。初期化までここで済ませる</summary>
	///   Initialize() の最後に呼ぶ
	/// <param name="params">前のシーンから引き継ぐ値。最初のシーンでは空</param>
	void SetScene(std::unique_ptr<Scene> scene, const std::string& params = "");

	/// <summary>このゲームのシーン工場を預ける</summary>
	///   Initialize() の中で、SetScene より前に呼ぶ
	///   エンジンは工場の中身を知らない。名前から作れることだけを知っている
	void SetSceneFactory(std::unique_ptr<AbstractSceneFactory> factory) {
		sceneFactory_ = std::move(factory);
	}

	/// <summary>終了を要求する。次のフレームの頭でループを抜ける</summary>
	///   ゲーム内のメニューから「終了」を押したときなどに使う
	void RequestEnd() { isEndRequest_ = true; }

private:
	/// <summary>フレームの頭の処理。true なら終了</summary>
	///   ImGui の Begin / End が必ず対になるよう、終了判定はこの中で済ませる
	bool ProcessFrameStart();

	// ────────────────────────────────────────────────────────────────
	// エンジンの道具
	//
	//   ここに書いた順に作られ、「逆順」に壊れる
	//   いま main.cpp が「上から順に書く」ことで守っている依存関係を、
	//   宣言の順番で表現し直している
	// ────────────────────────────────────────────────────────────────

	//   いちばん最初に作る ＝ いちばん最後に壊れる
	//     すべての ComPtr が解放されたあとに検査が走る
	D3DResourceLeakChecker leakChecker_;

	//   dxCommon_ と assetDatabase_ が参照を握るので、それらより前
	std::ofstream logStream_;

	WinApp           winApp_;
	DirectXCommon    dxCommon_;
	TextureManager   textureManager_;
	AssetDatabase    assetDatabase_;
	ModelManager     modelManager_;
	Object3dPipeline object3dPipeline_;
	ParticlePipeline particlePipeline_;
	PrimitiveDrawer  primitiveDrawer_;
	Input            input_;
	InputActions     inputActions_;
	UIDrawer         uiDrawer_;
	GameTime         gameTime_;
	//   音。DirectX とは独立しているので、壊れる順番を気にしなくてよい
	AudioManager     audioManager_;
	//   コンポーネントの型の一覧
	//     文字列と関数しか持たないので、壊れる順番を気にしなくてよい
	ComponentRegistry componentRegistry_;

	//   dxCommon_ より後に宣言する ＝ dxCommon_ より先に壊れる
	//     ImGui は内部で device と SRV ヒープを掴んでいる
	ImGuiManager imGuiManager_;

	//   エディタ。オフスクリーンを2枚持つので、dxCommon_ より先に壊れる必要がある
	//     GameScene から移してきた。シーンを増やしてもエディタは1つ
	Editor editor_;

	//   描画の段取り。ライトの定数バッファを持つので dxCommon_ より先に壊れる
	//     scene_ と editor_ は引数で受け取るので、所有も参照もしていない
	Renderer renderer_;

	//   上の道具のポインタを束ねたもの
	EngineContext context_{};

	//   シーンを作る工場。ゲームが作って預ける
	//     scene_ より前に宣言する ＝ scene_ より後に壊れる
	//       シーンを畳む処理が終わるまで、工場は生きていてよい
	std::unique_ptr<AbstractSceneFactory> sceneFactory_;

	//   いま動いているシーン
	//     いちばん最後に宣言する ＝ いちばん最初に壊れる
	//       ・オブジェクトが持つ ComPtr を dxCommon_ より先に解放するため
	//       ・editor_ が scene_ を指しているので、指す側より先に壊れるため
	std::unique_ptr<Scene> scene_;

	bool isEndRequest_ = false;
};