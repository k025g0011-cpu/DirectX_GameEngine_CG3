#pragma once

#include "MathUtility.h"   // UVTransform
#include "Scene.h"
#include "Sprite.h"

// 前方宣言
class Model;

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

	/// <summary>オブジェクトが動き終わったあとの処理</summary>
	///   UV の反映だけ。ライト集めは Renderer::CollectLights へ移した
	void OnLateUpdate() override;

private:
	/// <summary>設定パネルの中身（このゲーム固有）</summary>
	void DrawSettingsPanel(Editor& editor);

	/// <summary>デバッグパネルの中身（このゲーム固有）</summary>
	void DrawDebugPanel(Editor& editor);

	// ────────────────────────────────────────────────────────────────
	// 破棄の動作確認に使うオブジェクトの ID
	//   ポインタではなく ID で覚える
	//     ポインタは破棄後も住所が残るが、ID は FindById が nullptr を返す
	//   0 は「まだ決まっていない」を表すので、初期値はそのまま使える
	// ────────────────────────────────────────────────────────────────
	uint32_t suzanneId_ = 0;

	// ────────────────────────────────────────────────────────────────
	// モデル（ModelManager が所有。ここは借りているだけ）
	//   UV を毎フレーム書き換えるので、ここで握っておく必要がある
	// ────────────────────────────────────────────────────────────────
	Model* sphereModel_ = nullptr;

	// ────────────────────────────────────────────────────────────────
	// スプライト（まだコンポーネント化していない）
	// ────────────────────────────────────────────────────────────────
	Sprite sprite_;

	// ────────────────────────────────────────────────────────────────
	// ImGui で操作する値
	// ────────────────────────────────────────────────────────────────
	UVTransform uvTransformModel_{};
	UVTransform uvTransformSprite_{};

};