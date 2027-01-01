#pragma once

#include <array>
#include <cstdint>
#include <string_view>

// ════════════════════════════════════════════════════════════════════
// 当たり判定のレイヤー
//   オブジェクトの「種類」を表す番号と、その組み合わせを表すビット
//
//   なぜビットで持つのか
//     当たりたい相手は複数ある（弾は 敵 と 壁 の両方に当たる）
//     1つの数の桁で表せば、32種類ぶんを 4 バイトで持てる
//     調べるのも & 1回で済む
//
//   XInput の wButtons と同じ仕組み
// ════════════════════════════════════════════════════════════════════
namespace CollisionLayer {

	// ───── レイヤー番号（0〜31） ─────
	constexpr uint32_t kDefault = 0;
	constexpr uint32_t kPlayer = 1;
	constexpr uint32_t kEnemy = 2;
	constexpr uint32_t kPlayerBullet = 3;
	constexpr uint32_t kEnemyBullet = 4;
	constexpr uint32_t kWall = 5;
	constexpr uint32_t kPickup = 6;
	constexpr uint32_t kTrigger = 7;

	//   いま使っている数。増やすときは、名前のほうにも必ず足す
	constexpr uint32_t kCount = 8;

	// ───── 表示名（インスペクタで使う） ─────
	//   並び順は上の番号と必ず一致させること
	constexpr std::array<const char*, kCount> kNames{ {
		"Default", "Player", "Enemy", "PlayerBullet",
		"EnemyBullet", "Wall", "Pickup", "Trigger",
	} };

	/// <summary>レイヤー番号を、マスクの中の1つの桁に変える</summary>
	///   2 番なら 0b0000'0100
	constexpr uint32_t ToBit(uint32_t layer) { return 1u << layer; }

	/// <summary>全部のレイヤーを受け入れるマスク</summary>
	constexpr uint32_t kAll = 0xFFFFFFFFu;

	/// <summary>名前からレイヤー番号を引く。知らない名前は kDefault</summary>
	///   保存に番号を使うと、途中にレイヤーを足したときに
	///   保存済みファイルの意味がずれる。名前なら並べ替えてもずれない
	inline uint32_t FromName(std::string_view name) {

		for (uint32_t i = 0; i < kCount; ++i) {
			if (name == kNames[i]) {
				return i;
			}
		}

		return kDefault;
	}

}   // namespace CollisionLayer