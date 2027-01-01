#include "Respawn.h"

#include "GameObject.h"
#include "GravityBody.h"
#include "JsonUtility.h"
#include "Scene.h"

#include "externals/nlohmann/json.hpp"

#ifdef USE_IMGUI
#include "EditorField.h"
#include "externals/imgui/imgui.h"
#endif

// ════════════════════════════════════════════════════════════════════
// 毎フレーム、落ちていないか見る
// ════════════════════════════════════════════════════════════════════
void Respawn::Update() {

	//   まだ上にいるなら何もしない
	if (GetOwner()->GetTransform().translate.y >= fallThreshold_) {
		return;
	}

	//   先に戻してから知らせる
	//     受け取った側が位置を見たとき、もう戻っている状態にしたい
	DoRespawn();

	if (Scene* scene = GetOwner()->GetScene()) {

		GameEvent event{};
		event.name = eventName_;
		event.sender = GetOwner();

		scene->GetEvents().Send(event);
	}
}

// ════════════════════════════════════════════════════════════════════
// 定位置へ戻す
// ════════════════════════════════════════════════════════════════════
void Respawn::DoRespawn() {

	GetOwner()->GetTransform().translate = respawnPosition_;

	// ────────────────────────────────────────────────────────────────
	// ためた落下速度を捨てる
	//   位置だけ戻すと、最大速度のまま戻ることになり、
	//   次のフレームで床へ叩きつけられる
	//
	//   GravityBody が付いていないこともあるので、有無を確かめてから使う
	// ────────────────────────────────────────────────────────────────
	if (GravityBody* body = GetOwner()->GetComponent<GravityBody>()) {
		body->SetVelocity({ 0.0f, 0.0f, 0.0f });
	}
}

// ════════════════════════════════════════════════════════════════════
// インスペクタ
// ════════════════════════════════════════════════════════════════════
void Respawn::DrawInspector() {
#ifdef USE_IMGUI

	ImGui::DragFloat3("戻る場所", &respawnPosition_.x, 0.1f);
	ImGui::DragFloat("落ちたとみなす高さ", &fallThreshold_, 0.5f);

	if (ImGui::Button("いま戻す")) {
		DoRespawn();
	}

	EditorField::InputText("イベント名", eventName_);

#endif
}

// ════════════════════════════════════════════════════════════════════
// 保存と復元
// ════════════════════════════════════════════════════════════════════
void Respawn::Serialize(Json& out) const {

	JsonUtility::Write(out, "respawnPosition", respawnPosition_);

	out["fallThreshold"] = fallThreshold_;
	out["eventName"] = eventName_;
}

void Respawn::Deserialize(const Json& in) {

	respawnPosition_ = JsonUtility::Read(in, "respawnPosition", respawnPosition_);

	fallThreshold_ = in.value("fallThreshold", fallThreshold_);
	eventName_ = in.value("eventName", eventName_);
}