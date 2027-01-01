#pragma once

#include "CollisionLayer.h"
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
	void Serialize(Json& out) const override;
	void Deserialize(const Json& in) override;
	const char* GetTypeName() const override { return "BoxCollider"; }

	// ───── 自分固有の機能 ─────

	/// <summary>いまのワールド座標での箱</summary>
	///   持ち主の位置から毎フレーム作り直す。結果は保存しない
	AABB GetWorldAABB() const;

	const Vector3& GetCenter() const { return center_; }
	void SetCenter(const Vector3& center) { center_ = center; }

	const Vector3& GetSize() const { return size_; }
	void SetSize(const Vector3& size) { size_ = size; }

	/// <summary>通知だけして、すり抜けるか</summary>
	///   true  : アイテム、ダメージ範囲、ゴール地点
	///   false : 壁、床、箱（押し戻す）
	bool IsTrigger() const { return isTrigger_; }
	void SetTrigger(bool isTrigger) { isTrigger_ = isTrigger; }

	/// <summary>押し戻されない側か</summary>
	///   true  : 壁、地面（動かない）
	///   false : プレイヤー、敵、箱（動かされる）
	bool IsStatic() const { return isStatic_; }
	void SetStatic(bool isStatic) { isStatic_ = isStatic; }

	// ────────────────────────────────────────────────────────────────
	// レイヤー（自分は何で、どれと当たるか）
	// ────────────────────────────────────────────────────────────────

	/// <summary>自分の種類（CollisionLayer の番号）</summary>
	uint32_t GetLayer() const { return layer_; }
	void SetLayer(uint32_t layer) { layer_ = layer; }

	/// <summary>当たりたい相手のレイヤーを並べたビット</summary>
	uint32_t GetCollisionMask() const { return collisionMask_; }
	void SetCollisionMask(uint32_t mask) { collisionMask_ = mask; }

	/// <summary>この2つが当たる組み合わせか</summary>
	///   両方が相手のレイヤーを受け入れたときだけ true
	bool CanCollideWith(const BoxCollider& other) const;
private:
	// 持ち主の位置からのずれ
	//   足元に判定を置きたいときなどに使う
	Vector3 center_{ 0.0f, 0.0f, 0.0f };

	// 箱の大きさ（辺の長さ。半分ではない）
	Vector3 size_{ 1.0f, 1.0f, 1.0f };


	// 通知だけして、すり抜けるか
	//   既定は false（押し戻す）
	//     壁や床のほうが数が多いので、よく使うほうを既定にする
	bool isTrigger_ = false;

	// 押し戻されない側か
	//   既定は false（動かされる）
	//     うっかり壁扱いになって「動かない」より、
	//     うっかり動くほうが原因に気づきやすい
	bool isStatic_ = false;

	// 自分の種類
	uint32_t layer_ = CollisionLayer::kDefault;

	// 当たりたい相手
	//   既定は「全部」。絞りたくなってから絞る
	//     既定で絞ると、設定し忘れたものが静かに当たらなくなる
	uint32_t collisionMask_ = CollisionLayer::kAll;
};