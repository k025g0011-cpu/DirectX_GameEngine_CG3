#pragma once

#include <string>

#include "Component.h"

// ════════════════════════════════════════════════════════════════════
// 落ちたら定位置へ戻す
//   当たり判定ではなく高さで見る
//     下に箱を置く方式だと、その箱の外へ落ちたときに拾えない
//     高さなら、どこへ落ちても必ず引っかかる
//
//   残機のことは知らない
//     「落ちた」と「残機が減る」は、ゲームごとに違うルール
//     起きたことだけ知らせて、その先はゲーム側が決める
// ════════════════════════════════════════════════════════════════════
class Respawn : public Component {
public:
	// ───── Component の実装 ─────
	void Update() override;
	void DrawInspector() override;
	void Serialize(Json& out) const override;
	void Deserialize(const Json& in) override;
	const char* GetTypeName() const override { return "Respawn"; }

	// ───── 自分固有の機能 ─────

	/// <summary>戻る場所</summary>
	const Vector3& GetRespawnPosition() const { return respawnPosition_; }
	void SetRespawnPosition(const Vector3& position) { respawnPosition_ = position; }

	/// <summary>この高さより下へ行ったら落ちたとみなす</summary>
	float GetFallThreshold() const { return fallThreshold_; }
	void SetFallThreshold(float y) { fallThreshold_ = y; }

	/// <summary>戻したあとに知らせる名前</summary>
	const std::string& GetEventName() const { return eventName_; }
	void SetEventName(const std::string& name) { eventName_ = name; }

	/// <summary>いますぐ定位置へ戻す（落ちていなくても）</summary>
	///   ゲーム側からやり直しをさせたいときにも使える
	void DoRespawn();

private:
	Vector3 respawnPosition_{ 0.0f, 0.0f, 0.0f };

	// ステージのいちばん下より、十分に低くしておく
	float fallThreshold_ = -10.0f;

	// 戻したあとに知らせる名前
	std::string eventName_ = "PlayerRespawned";
};