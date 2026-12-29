#pragma once

#include "Component.h"   // AABB / Vector3 も、この中の MathUtility.h 経由で入る

// ════════════════════════════════════════════════════════════════════
// 箱の当たり判定
//   持ち主の位置に付いてくる、傾かない直方体を1つ持つ
//
//   回転は反映しない
//     AABB は定義上「軸に沿った箱」なので、傾けられない
//     持ち主を回しても、判定の箱は回らない
//     回る判定が必要になったら、別の形（OBB や球）を足す
//
//   スケールは反映する
//     オブジェクトを小さくしたら、当たりも小さくなってほしいため
// ════════════════════════════════════════════════════════════════════
class BoxCollider : public Component {
public:
	// ───── Component の実装 ─────
	void DrawInspector() override;
	void DrawGizmos(PrimitiveDrawer& drawer) const override;
	const char* GetTypeName() const override { return "BoxCollider"; }

	// ───── 自分固有の機能 ─────

	/// <summary>いまのワールド座標での箱</summary>
	///   持ち主の位置から毎フレーム作り直す。結果は保存しない
	AABB GetWorldAABB() const;

	const Vector3& GetCenter() const { return center_; }
	void SetCenter(const Vector3& center) { center_ = center; }

	const Vector3& GetSize() const { return size_; }
	void SetSize(const Vector3& size) { size_ = size; }

private:
	// 持ち主の位置からのずれ
	//   足元に判定を置きたいときなどに使う
	Vector3 center_{ 0.0f, 0.0f, 0.0f };

	// 箱の大きさ（辺の長さ。半分ではない）
	Vector3 size_{ 1.0f, 1.0f, 1.0f };
};