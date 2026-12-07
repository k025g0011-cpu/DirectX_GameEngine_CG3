#pragma once

#include <cstdint>
#include <d3d12.h>
#include <memory>
#include <string>
#include <vector>
#include <wrl.h>

#include "MathUtility.h"
#include "Object3dStructs.h"   // DirectionalLight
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
	/// <summary>シーンの中身を描く。描画先とカメラは Framework が決めている</summary>
	void Draw(const CameraData& camera) override;

	/// <summary>このゲーム固有の ImGui パネル</summary>
	void DrawPanels(Editor& editor) override;

protected:
	/// <summary>モデルの読み込みとオブジェクトの配置</summary>
	void OnInitialize() override;

	/// <summary>オブジェクトが動き終わったあとの処理</summary>
	///   ライト集めと UV の反映。どちらも最終状態が必要
	void OnLateUpdate() override;

private:
	/// <summary>シーン共通の定数（ライト・カメラ）をルートに設定する</summary>
	///   ルートシグネチャを設定し直すと引数が無効になるので、そのたびに呼ぶ
	void SetSceneConstants(const CameraData& camera);

	/// <summary>シーン内のライトを集めて定数バッファに詰める</summary>
	void CollectLights();

	/// <summary>設定パネルの中身（このゲーム固有）</summary>
	void DrawSettingsPanel(Editor& editor);

	/// <summary>デバッグパネルの中身（このゲーム固有）</summary>
	void DrawDebugPanel(Editor& editor);

	// ────────────────────────────────────────────────────────────────
	// モデル（ModelManager が所有。ここは借りているだけ）
	// ────────────────────────────────────────────────────────────────
	Model* sphereModel_ = nullptr;
	Model* suzanneModel_ = nullptr;

	GameObject* sphereObject_ = nullptr;
	GameObject* suzanneObject_ = nullptr;
	GameObject* particleObject_ = nullptr;
	// ────────────────────────────────────────────────────────────────
	// スプライト（まだコンポーネント化していない）
	// ────────────────────────────────────────────────────────────────
	Sprite sprite_;

	// ────────────────────────────────────────────────────────────────
	// カメラの位置（鏡面反射用。シーンに1つ）
	// ────────────────────────────────────────────────────────────────
	Microsoft::WRL::ComPtr<ID3D12Resource> cameraResource_;
	CameraForGPU* cameraData_ = nullptr;


	// ────────────────────────────────────────────────────────────────
	// ライトの個数（毎フレーム CollectLights が書き換える）
	// ────────────────────────────────────────────────────────────────
	Microsoft::WRL::ComPtr<ID3D12Resource> lightCountResource_;
	LightCount* lightCountData_ = nullptr;

	// ────────────────────────────────────────────────────────────────
	// 平行光源（シーンに1つ）
	// ────────────────────────────────────────────────────────────────
	Microsoft::WRL::ComPtr<ID3D12Resource> directionalLightResource_;
	DirectionalLight* directionalLightData_ = nullptr;

	// ────────────────────────────────────────────────────────────────
	// 点光源
	// ────────────────────────────────────────────────────────────────
	Microsoft::WRL::ComPtr<ID3D12Resource> pointLightResource_;
	PointLight* pointLightData_ = nullptr;

	// ────────────────────────────────────────────────────────────────
	// スポットライト
	// ────────────────────────────────────────────────────────────────
	Microsoft::WRL::ComPtr<ID3D12Resource> spotLightResource_;
	SpotLight* spotLightData_ = nullptr;
	// ────────────────────────────────────────────────────────────────
	// ImGui で操作する値
	// ────────────────────────────────────────────────────────────────
	UVTransform uvTransformModel_{};
	UVTransform uvTransformSprite_{};

};