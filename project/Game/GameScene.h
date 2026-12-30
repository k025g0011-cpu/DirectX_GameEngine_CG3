#pragma once

#include "MathUtility.h"   // UVTransform
#include "Scene.h"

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

	/// <summary>ゲームのロジック。オブジェクトの更新より前に走る</summary>
	///   画面に出す表示（HUD）もここで積む
	void OnUpdate() override;

	/// <summary>オブジェクトが動き終わったあとの処理</summary>
	///   UV の反映だけ。ライト集めは Renderer::CollectLights へ移した
	void OnLateUpdate() override;

private:
	/// <summary>設定パネルの中身（このゲーム固有）</summary>
	void DrawSettingsPanel(Editor& editor);

	/// <summary>デバッグパネルの中身（このゲーム固有）</summary>
	void DrawDebugPanel(Editor& editor);

	// ────────────────────────────────────────────────────────────────
	// モデル（ModelManager が所有。ここは借りているだけ）
	//   UV を毎フレーム書き換えるので、ここで握っておく必要がある
	// ────────────────────────────────────────────────────────────────
	Model* sphereModel_ = nullptr;


	// ────────────────────────────────────────────────────────────────
	// HUD で使うテクスチャ
	//   TextureManager が所有している。ここは番号を借りているだけ
	//   毎フレーム Load を呼ばずに済むよう、初期化で1回だけ取る
	// ────────────────────────────────────────────────────────────────
	uint32_t uvCheckerTextureIndex_ = 0;
	uint32_t particleTextureIndex_ = 0;

	// HUD を動かして見せるための時間（確認用）
	float hudTimer_ = 0.0f;


	// ────────────────────────────────────────────────────────────────
	// ImGui で操作する値
	// ────────────────────────────────────────────────────────────────
	UVTransform uvTransformModel_{};

};