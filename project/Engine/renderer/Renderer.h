#pragma once

#include <cstdint>
#include <d3d12.h>
#include <memory>
#include <vector>
#include <wrl.h>

#include "CameraData.h"
#include "EngineContext.h"
#include "Object3dStructs.h"   // DirectionalLight / PointLight / SpotLight / LightCount / CameraForGPU

// 前方宣言
//   どれもポインタ・参照でしか受けないので、実体は .cpp で include する
class Editor;
class ParticleEmitter;
class RenderTexture;
class Scene;

// ════════════════════════════════════════════════════════════════════
// 描画の段取りを持つ係
//
//   「何があるか」はシーンが答え、「どこに・どのカメラで」はエディタが答える
//   この2つを受け取って、どの順で何を描くかだけを決める
//
//   ── 描く順番 ──
//     ① 描画先に切り替える
//     ② 線（自前の RootSignature / PSO に切り替わる）
//     ③ Object3d パイプライン ＋ シーン共通の定数（ライト・カメラ）
//     ④ 全オブジェクト
//     ⑤ パーティクル（専用パイプライン）
//     ⑥ Object3d に戻して、シーン固有の追加描画
//     ⑦ 画面に貼る 2D（UI）。一番手前なので最後
//
//   ── なぜライトを持つのか ──
//     ライトは「シーンに1組」あるもので、ゲーム固有ではない。
//     定数バッファのアドレスをルートに設定するのも描画の仕事なので、
//     集める側と設定する側を同じクラスに置いた
// ════════════════════════════════════════════════════════════════════
class Renderer {
public:
	/// <summary>定数バッファを作る。道具が揃ってから呼ぶ</summary>
	void Initialize(const EngineContext& context);

	/// <summary>1フレームぶん描く</summary>
	/// <param name="scene">何を描くか</param>
	/// <param name="editor">どこに・どのカメラで描くか</param>
	/// <returns>描いた先。呼び出し側がバックバッファへコピーするために使う</returns>
	RenderTexture& Render(Scene& scene, Editor& editor);

private:
	// ────────────────────────────────────────────────────────────────
	// Render の内訳
	// ────────────────────────────────────────────────────────────────

	/// <summary>デバッグ用の線をまとめて描く</summary>
	void DrawLines(Scene& scene, Editor& editor, const CameraData& camera);

	/// <summary>全オブジェクトを描く</summary>
	void DrawObjects(Scene& scene, const CameraData& camera);

	/// <summary>パーティクルを描く（専用パイプラインに切り替わる）</summary>
	void DrawParticles(Scene& scene, const CameraData& camera);

	/// <summary>シーン内のライトを集めて定数バッファに詰める</summary>
	///   オブジェクトの更新が終わった後でないと、位置が1フレーム古くなる
	void CollectLights(Scene& scene);

	/// <summary>シーン共通の定数（ライト・カメラ）をルートに設定する</summary>
	///   ルートシグネチャを設定し直すと引数が無効になるので、そのたびに呼ぶ
	void SetSceneConstants(const CameraData& camera);

	/// <summary>定数バッファを1本作って Map する</summary>
	///   同じ4行が5回続くので関数にまとめた
	template <class T>
	T* CreateMappedBuffer(Microsoft::WRL::ComPtr<ID3D12Resource>& resource,
		uint32_t elementCount, const wchar_t* debugName);

	// ────────────────────────────────────────────────────────────────
	// 借りている道具
	// ────────────────────────────────────────────────────────────────
	EngineContext context_{};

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
	// 光源3種（どれも StructuredBuffer。個数は lightCountData_ が持つ）
	// ────────────────────────────────────────────────────────────────
	Microsoft::WRL::ComPtr<ID3D12Resource> directionalLightResource_;
	DirectionalLight* directionalLightData_ = nullptr;

	Microsoft::WRL::ComPtr<ID3D12Resource> pointLightResource_;
	PointLight* pointLightData_ = nullptr;

	Microsoft::WRL::ComPtr<ID3D12Resource> spotLightResource_;
	SpotLight* spotLightData_ = nullptr;

	// ────────────────────────────────────────────────────────────────
	// パーティクルの収集先
	//   メンバにしてあるのは、毎フレーム・毎オブジェクトで
	//   vector を作り直さないため（確保と解放を繰り返さない）
	// ────────────────────────────────────────────────────────────────
	std::vector<ParticleEmitter*> emitters_;
};