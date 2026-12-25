#include "LifecycleProbe.h"

#include "GameObject.h"
#include "Lifetime.h"
#include "Scene.h"

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif

// ════════════════════════════════════════════════════════════════════
// 動き始めた
// ════════════════════════════════════════════════════════════════════
void LifecycleProbe::OnEnable() {
	++enableCount_;
}

// ════════════════════════════════════════════════════════════════════
// 止まった
// ════════════════════════════════════════════════════════════════════
void LifecycleProbe::OnDisable() {
	++disableCount_;
}

// ════════════════════════════════════════════════════════════════════
// 消える直前
//   ここで新しいオブジェクトを作れることの確認も兼ねている
//     Scene::RemoveDestroyedObjects の ① を添字で回しているので、
//     この中で gameObjects_ が伸びても壊れない
// ════════════════════════════════════════════════════════════════════
void LifecycleProbe::OnDestroy() {

	Scene* scene = GetOwner()->GetScene();

	if (scene == nullptr) {
		return;
	}

	//   見た目は付けない。ヒエラルキーに3秒だけ現れて消える
	GameObject* mark = scene->CreateGameObject("OnDestroy が呼ばれた");

	mark->GetTransform().translate = GetOwner()->GetTransform().translate;
	mark->AddComponent<Lifetime>(3.0f);
}

// ════════════════════════════════════════════════════════════════════
// インスペクタ
// ════════════════════════════════════════════════════════════════════
void LifecycleProbe::DrawInspector() {
#ifdef USE_IMGUI

	ImGui::Text("OnEnable  : %u 回", enableCount_);
	ImGui::Text("OnDisable : %u 回", disableCount_);

#endif
}