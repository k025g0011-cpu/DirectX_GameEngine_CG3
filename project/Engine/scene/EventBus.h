#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

class GameObject;

// ════════════════════════════════════════════════════════════════════
// 起きたことを表す
//   投げる側と受ける側の間で、これ1つだけをやり取りする
//   増やしたくなったら、この構造体に項目を足せば全員に届く
// ════════════════════════════════════════════════════════════════════
struct GameEvent {

	// 何が起きたか（"CoinCollected" など）
	//   その場限りの受け渡しなので、覗き窓で足りる
	std::string_view name;

	// 誰が起こしたか。不要なら nullptr のまま
	GameObject* sender = nullptr;

	// 付随する数（点数など）。使わないイベントは 0 のまま
	int value = 0;
};

// ════════════════════════════════════════════════════════════════════
// 名前で知らせ合う掲示板
//   投げる側は、誰が聞いているか知らない
//   聞く側は、誰が投げたか知らなくてよい
//
//   なぜ間に挟むのか
//     Coin が GameScene を直接呼ぶと、Coin は GameScene なしでは動かなくなる
//     名前で繋げば、どちらも相手のクラスを知らずに済む
//     しかも名前は文字列なので、シーンファイルに保存できる
// ════════════════════════════════════════════════════════════════════
class EventBus {
public:
	//   受け取ったときに走る処理
	using Handler = std::function<void(const GameEvent&)>;

	/// <summary>この名前のイベントを聞く</summary>
	/// <returns>解除に使う番号。0 は「登録できなかった」</returns>
	uint32_t Subscribe(std::string_view name, Handler handler);

	/// <summary>登録を解除する</summary>
	///   その場では外さず、印を付けるだけ
	///     配っている最中に呼ばれても壊れないようにするため
	void Unsubscribe(uint32_t id);

	/// <summary>起きたことを、聞いている人全員に配る</summary>
	void Send(const GameEvent& event);

	/// <summary>解除の印が付いたものを取り除く</summary>
	///   Scene::Update の最後だけが呼ぶ
	void RemoveMarked();

	/// <summary>いま登録されている数（デバッグ表示用）</summary>
	size_t GetHandlerCount() const { return entries_.size(); }

private:
	struct Entry {
		uint32_t    id = 0;
		std::string name;      // 覗き窓ではなく実体で持つ（登録は残り続けるため）
		Handler     handler;
		bool        isRemoved = false;
	};

	std::vector<Entry> entries_;

	// 次に配る番号。1 から始める（0 は「無効」を表す）
	uint32_t nextId_ = 1;
};