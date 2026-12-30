#include "Renderer.h"

#include <cassert>

#include "DirectXCommon.h"
#include "Editor.h"
#include "GameObject.h"
#include "LightComponent.h"
#include "Object3dPipeline.h"
#include "ParticleEmitter.h"
#include "PrimitiveDrawer.h"
#include "RenderTexture.h"
#include "Scene.h"
#include "UIDrawer.h"

using Microsoft::WRL::ComPtr;

// ════════════════════════════════════════════════════════════════════
// 定数バッファを1本作って Map する
//   「作る → 名前を付ける → Map する」の3手順が5回続くのでまとめた
//   Unmap は呼ばない。UPLOAD ヒープなので Map したまま毎フレーム書く
// ════════════════════════════════════════════════════════════════════
template <class T>
T* Renderer::CreateMappedBuffer(ComPtr<ID3D12Resource>& resource,
	uint32_t elementCount, const wchar_t* debugName) {

	assert(elementCount > 0);

	resource = context_.dxCommon->CreateBufferResource(sizeof(T) * elementCount);
	resource->SetName(debugName);

	T* mapped = nullptr;
	resource->Map(0, nullptr, reinterpret_cast<void**>(&mapped));

	return mapped;
}

// ════════════════════════════════════════════════════════════════════
// 初期化
//   定数バッファを5本作るだけ。中身は毎フレーム書き換える
// ════════════════════════════════════════════════════════════════════
void Renderer::Initialize(const EngineContext& context) {

	context_ = context;

	// ───── カメラの位置（鏡面反射の視線計算に使う） ─────
	cameraData_ = CreateMappedBuffer<CameraForGPU>(
		cameraResource_, 1, L"RendererCameraBuffer");
	cameraData_->worldPosition = Vector3{ 0.0f, 0.0f, 0.0f };

	// ───── ライトの個数 ─────
	lightCountData_ = CreateMappedBuffer<LightCount>(
		lightCountResource_, 1, L"RendererLightCountBuffer");

	// ───── 光源3種 ─────
	//   既定値のリセットは不要
	//     「使わない枠」は個数で切るので、中身がゴミでも読まれない
	directionalLightData_ = CreateMappedBuffer<DirectionalLight>(
		directionalLightResource_, kMaxDirectionalLights, L"RendererDirectionalLightBuffer");

	pointLightData_ = CreateMappedBuffer<PointLight>(
		pointLightResource_, kMaxPointLights, L"RendererPointLightBuffer");

	spotLightData_ = CreateMappedBuffer<SpotLight>(
		spotLightResource_, kMaxSpotLights, L"RendererSpotLightBuffer");

	// ───── パーティクル収集用の容量をあらかじめ確保しておく ─────
	//   1フレーム目から確保が起きないようにするだけ。無くても動く
	emitters_.reserve(8);
}

// ════════════════════════════════════════════════════════════════════
// 1フレームぶん描く
//   この関数だけが「描く順番」を知っている
// ════════════════════════════════════════════════════════════════════
RenderTexture& Renderer::Render(Scene& scene, Editor& editor) {

	// ────────────────────────────────────────────────────────────────
	// ① どこに・どのカメラで描くかをエディタに訊く
	//     カメラは1回だけ取る。2回取ると途中でビューが切り替わったとき食い違う
	// ────────────────────────────────────────────────────────────────
	RenderTexture& target = editor.GetActiveRenderTexture();
	const CameraData camera = editor.GetCameraData();

	// ────────────────────────────────────────────────────────────────
	// ② ライトを集める
	//     コマンドを積む前に、GPU が読むメモリを今フレームの値にしておく
	// ────────────────────────────────────────────────────────────────
	CollectLights(scene);

	// ────────────────────────────────────────────────────────────────
	// ③ ここから描画先がオフスクリーンになる
	// ────────────────────────────────────────────────────────────────
	target.PreDraw();

	//    ③-a 線（自前の RootSignature / PSO に切り替わる）
	DrawLines(scene, editor, camera);

	//    ③-b 3D用パイプラインに設定する
	//         SetPipeline のたびにルート引数が無効になるので、定数を設定し直す
	context_.object3dPipeline->SetPipeline();
	SetSceneConstants(camera);

	//    ③-c 全オブジェクト
	DrawObjects(scene, camera);

	//    ③-d パーティクル（専用パイプラインに切り替わる）
	DrawParticles(scene, camera);

	//    ③-e シーン固有の追加描画（スプライトなど）
	//         ③-d でパイプラインが切り替わっているので、戻してから渡す
	context_.object3dPipeline->SetPipeline();
	SetSceneConstants(camera);
	scene.Draw(camera);

	//    ③-f 画面に貼る 2D（UI）。一番手前なので最後に描く
	//         シーンが途中でパイプラインを変えているかもしれないので、戻してから
	//         積んだものはここで全部描かれて空になる
	//
	//         UI は透明度を使うので、ブレンドを「通常」にする
	//           省略すると「ブレンドなし」になり、文字の周りに
	//           透明度 0 がそのまま残って、四角い穴が開く
	context_.object3dPipeline->SetPipeline(BlendMode::Normal);
	SetSceneConstants(camera);
	context_.uiDrawer->Draw();

	target.PostDraw();

	return target;
}

// ════════════════════════════════════════════════════════════════════
// デバッグ用の線
//   PrimitiveDrawer は線を溜めるだけなので、Reset と Draw の間なら
//   どこで積んでもよい。ここで一括して描き切る
// ════════════════════════════════════════════════════════════════════
void Renderer::DrawLines(Scene& scene, Editor& editor, const CameraData& camera) {

	PrimitiveDrawer& drawer = *context_.primitiveDrawer;

	drawer.Reset();

	//   グリッドと座標軸はエディタの備品。出すかどうかも Editor が判断する
	editor.DrawEditorGizmos();

	//   オブジェクトのデバッグ線はシーンが積む。出すかはエディタに訊く
	//     デバッグ表示は編集ビューのときだけ。ゲーム画面には出さない
	if (editor.IsGizmosVisible() && editor.GetViewMode() == ViewMode::Edit) {
		scene.DrawGizmos();
	}

	drawer.Draw(camera.viewProjectionMatrix);
}

// ════════════════════════════════════════════════════════════════════
// 全オブジェクト
//   パイプラインとシーン定数は呼び出し側が設定済み
// ════════════════════════════════════════════════════════════════════
void Renderer::DrawObjects(Scene& scene, const CameraData& camera) {

	for (const std::unique_ptr<GameObject>& gameObject : scene.GetGameObjects()) {
		gameObject->Draw(camera);
	}
}

// ════════════════════════════════════════════════════════════════════
// パーティクル（専用パス）
//   パーティクルは別のパイプラインを使うので、オブジェクトのループの
//   中では描けない。途中で切り替えると後続の MeshRenderer が壊れる
// ════════════════════════════════════════════════════════════════════
void Renderer::DrawParticles(Scene& scene, const CameraData& camera) {

	for (const std::unique_ptr<GameObject>& gameObject : scene.GetGameObjects()) {

		//   親が止まっていれば、子のパーティクルも描かない
		if (!gameObject->IsActiveInHierarchy()) {
			continue;
		}

		//   ParticleEmitter を持つオブジェクトだけ拾う
		gameObject->GetComponents<ParticleEmitter>(emitters_);

		for (ParticleEmitter* emitter : emitters_) {

			if (!emitter->IsEnabled()) {
				continue;
			}

			emitter->DrawParticles(camera);
		}
	}
}

// ════════════════════════════════════════════════════════════════════
// シーン内のライトを集めて定数バッファに詰める
//   シェーダは個数ぶんしか読まないので、余った枠は触らなくてよい
// ════════════════════════════════════════════════════════════════════
void Renderer::CollectLights(Scene& scene) {

	uint32_t directionalCount = 0;
	uint32_t pointCount = 0;
	uint32_t spotCount = 0;

	for (const std::unique_ptr<GameObject>& gameObject : scene.GetGameObjects()) {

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
// シーン共通の定数をルートに設定する
//   ルートシグネチャを設定し直すと、それまでの引数は全部無効になる
//     SetPipeline() を呼ぶたびに、この関数も呼び直す必要がある
// ════════════════════════════════════════════════════════════════════
void Renderer::SetSceneConstants(const CameraData& camera) {

	ID3D12GraphicsCommandList* commandList = context_.dxCommon->GetCommandList().Get();

	// カメラの位置を GPU へ送る（鏡面反射の視線計算に使う）
	cameraData_->worldPosition = camera.worldPosition;

	// --- CBV として渡す ----------------------------

	commandList->SetGraphicsRootConstantBufferView(
		Object3dPipeline::kRootParameterLightCount,
		lightCountResource_->GetGPUVirtualAddress());

	commandList->SetGraphicsRootConstantBufferView(
		Object3dPipeline::kRootParameterCamera,
		cameraResource_->GetGPUVirtualAddress());

	// --- StructuredBuffer（配列）なので SRV として渡す ----------------------------

	commandList->SetGraphicsRootShaderResourceView(
		Object3dPipeline::kRootParameterDirectionalLights,
		directionalLightResource_->GetGPUVirtualAddress());

	commandList->SetGraphicsRootShaderResourceView(
		Object3dPipeline::kRootParameterPointLights,
		pointLightResource_->GetGPUVirtualAddress());

	commandList->SetGraphicsRootShaderResourceView(
		Object3dPipeline::kRootParameterSpotLights,
		spotLightResource_->GetGPUVirtualAddress());
}