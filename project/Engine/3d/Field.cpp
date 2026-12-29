#include "Field.h"

#include "Particle.h"
#include "PrimitiveDrawer.h"

#ifdef USE_IMGUI
#include "externals/imgui/imgui.h"
#endif


// ════════════════════════════════════════════════════════════════════
// 効果範囲の「形」を線で描く
//   有効／無効で色を変える。無効でも位置は見えるようにしておく
//   描くかどうかの判断は、非 virtual の Field::DrawGizmos が済ませている
// ════════════════════════════════════════════════════════════════════
void Field::DrawAreaGizmos(PrimitiveDrawer& drawer) const {

	const Vector4 color = isEnabled_
		? Vector4{ 0.3f, 0.8f, 1.0f, 1.0f }     // 有効：水色
	: Vector4{ 0.3f, 0.35f, 0.4f, 1.0f };   // 無効：くすんだ灰青

	drawer.DrawAABB(area_, color);
}

// ════════════════════════════════════════════════════════════════════
// インスペクタ
//   どの場にも共通の設定をここで描き、最後に派生固有の設定を描かせる
//   呼ぶ側はこの1つを呼べばよい
// ════════════════════════════════════════════════════════════════════
void Field::DrawInspector() {
#ifdef USE_IMGUI

	//   「有効」は呼ぶ側がヘッダ行に置く（折りたたんだままでも押せるように）
	//   ここには、開いたときだけ見えればよい設定を並べる
	ImGui::Checkbox("ギズモ", &isGizmoVisible_);
	ImGui::SameLine();
	ImGui::Checkbox("範囲で絞る", &isAreaLimited_);

	//   範囲で絞らないときは AABB をいじっても意味がないので、触れなくする
	//   BeginDisabled と EndDisabled は、必ず対で呼ぶ
	ImGui::BeginDisabled(!isAreaLimited_);
	{
		ImGui::DragFloat3("範囲 min", &area_.min.x, 0.1f);
		ImGui::DragFloat3("範囲 max", &area_.max.x, 0.1f);

		//   ドラッグ中に min が max を追い越すことがある
		area_.Normalize();
	}
	ImGui::EndDisabled();

	ImGui::Separator();

	//   ここから下は派生が描く
	DrawOwnInspector();

#endif
}

// ════════════════════════════════════════════════════════════════════
// 加速度を与える
//   加速度 → 速度 → 位置 の2段階。位置は ParticleSystem が進める
// ════════════════════════════════════════════════════════════════════
void AccelerationField::Apply(Particle& particle, float deltaTime) const {

	// 加速度は「1秒あたりの速度の変化量」なので、経過秒数を掛ける
	particle.velocity += acceleration_ * deltaTime;
}

// ════════════════════════════════════════════════════════════════════
// インスペクタ（この場だけの設定）
//   有効・範囲・ギズモは基底が描くので、ここでは加速度だけ
// ════════════════════════════════════════════════════════════════════
void AccelerationField::DrawOwnInspector() {
#ifdef USE_IMGUI
	ImGui::DragFloat3("加速度", &acceleration_.x, 0.1f);
#endif
}
