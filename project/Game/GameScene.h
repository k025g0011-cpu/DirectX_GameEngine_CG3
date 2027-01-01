#pragma once

#include "MathUtility.h"   // UVTransform
#include "Scene.h"

// 前方宣言
class Model;
class CameraFollow;

// ════════════════════════════════════════════════════════════════════
// ゲームのシーン
//   このゲームで「何を出して、どう動かして、どう描くか」を持つ
//   エンジンの道具は EngineContext 経由で借りる
//   エディタの画面構成は Editor に任せる
// ════════════════════════════════════════════════════════════════════
class GameScene : public Scene {
public:
public:
	/// <summary>このシーンにしか無いものを描く</summary>
	///   パイプラインとシーン共通の定数（ライト・カメラ）は Renderer が設定済み
	///   全オブジェクトとパーティクルも Renderer が描き終えている
	void Draw(const CameraData& camera) override;

	/// <summary>このゲーム固有の ImGui パネル</summary>
	void DrawPanels(Editor& editor) override;

protected:
	/// <summary>モデルの読み込みとオブジェクトの配置</summary>
	void OnInitialize() override;

	/// <summary>ゲームのロジック。オブジェクトの更新より前に走る</summary>
	///   画面に出す表示（HUD）もここで積む
	void OnUpdate() override;

	/// <summary>オブジェクトが動き終わったあとの処理</summary>
	///   UV の反映だけ。ライト集めは Renderer::CollectLights へ移した
	void OnLateUpdate() override;

private:

	/// <summary>足場を1つ置く</summary>
	///   「箱を作る → 位置と大きさ → 見た目 → 当たり判定」の4手順が
	///   足場の数だけ並ぶので、関数にまとめる
	/// <param name="size">ワールドでの大きさ（そのままスケールになる）</param>
	GameObject* CreatePlatform(const std::string& name,
		const Vector3& position, const Vector3& size);

	/// <summary>コインを1枚置く</summary>
	///   置いた数をここで数えるので、呼ぶ側は位置だけ決めればよい
	GameObject* CreateCoin(const Vector3& position);

	/// <summary>ゴールを置く</summary>
	GameObject* CreateGoal(const Vector3& position, const Vector3& size);

	/// <summary>掲示板に聞き役を登録する</summary>
	///   解除しないのは、掲示板がこのシーンの持ち物だから
	///   シーンが消えれば掲示板ごと消えるので、解除漏れが起きない
	void SubscribeEvents();

	/// <summary>ステージをコードで組む</summary>
	///   シーンファイルが無いときの道
	///   ここを実行して保存すれば、ファイルを作り直せる
	void BuildStage();

	/// <summary>置かれているものの中から、よく使うものを探し出す</summary>
	///   ファイルから読んだ場合、コード側はどれが何か知らない
	///   名前と付いているコンポーネントで見分ける
	void CollectSceneObjects();

	/// <summary>プレイヤーが落ちたとき</summary>
	///   Respawn に預ける処理の中身。ラムダに直接書くと長くなるので関数にする
	void OnPlayerFell();

	/// <summary>ゴールに触れたとき</summary>
	void OnGoalReached();

	/// <summary>遊びを終わらせる。クリアも力尽きたときも、ここを通る</summary>
	///   止める処理が同じなので、分けずに引数で見分ける
	/// <param name="cleared">ゴールしたなら true</param>
	void FinishGame(bool cleared);

	/// <summary>設定パネルの中身（このゲーム固有）</summary>
	void DrawSettingsPanel(Editor& editor);

	/// <summary>デバッグパネルの中身（このゲーム固有）</summary>
	void DrawDebugPanel(Editor& editor);

	// ────────────────────────────────────────────────────────────────
	// モデル（ModelManager が所有。ここは借りているだけ）
	//   UV を毎フレーム書き換えるので、ここで握っておく必要がある
	// ────────────────────────────────────────────────────────────────
	Model* sphereModel_ = nullptr;
	Model* boxModel_ = nullptr;

	// ────────────────────────────────────────────────────────────────
	// HUD で使うテクスチャ
	//   TextureManager が所有している。ここは番号を借りているだけ
	//   毎フレーム Load を呼ばずに済むよう、初期化で1回だけ取る
	// ────────────────────────────────────────────────────────────────
	uint32_t uvCheckerTextureIndex_ = 0;
	uint32_t particleTextureIndex_ = 0;

	// ────────────────────────────────────────────────────────────────
	// ゲームの進み具合
	//   コインが拾われたときに、預けた処理から書き換えられる
	// ────────────────────────────────────────────────────────────────
	int score_ = 0;
	int coinsCollected_ = 0;
	int coinsTotal_ = 0;
	int lives_ = 3;

	// 遊んでいた時間。終わったら止まる
	float playTime_ = 0.0f;

	// 終わったあと、結果画面へ移るまでの待ち時間
	float endTimer_ = 0.0f;

	// 終わったか。クリアでも力尽きても true になる
	bool isFinished_ = false;

	// その終わり方がクリアだったか
	bool isCleared_ = false;

	// ────────────────────────────────────────────────────────────────
	// よく使うオブジェクト（Scene が所有。ここは借りているだけ）
	//   毎フレーム FindByName で探し直さずに済む
	//   シーンと寿命を共にするので、途中で無効にはならない
	// ────────────────────────────────────────────────────────────────
	GameObject* player_ = nullptr;
	CameraFollow* cameraFollow_ = nullptr;

	// ────────────────────────────────────────────────────────────────
	// ImGui で操作する値
	// ────────────────────────────────────────────────────────────────
	UVTransform uvTransformModel_{};

};