#include "Respawn.h"

#include "GameObject.h"
#include "GravityBody.h"

#ifdef USE_IMGUI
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

	if (onRespawned_) {
		onRespawned_();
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

	ImGui::TextDisabled("%s",
		onRespawned_ ? "戻したあとの処理：設定済み" : "戻したあとの処理：なし");

#endif
}