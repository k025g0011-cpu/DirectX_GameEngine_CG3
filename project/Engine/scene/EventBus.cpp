#include "EventBus.h"

// ════════════════════════════════════════════════════════════════════
// 聞き役を登録する
// ════════════════════════════════════════════════════════════════════
uint32_t EventBus::Subscribe(std::string_view name, Handler handler) {

	//   名前が空、または処理が空なら、登録しても何も起きない
	if (name.empty() || !handler) {
		return 0;
	}

	const uint32_t id = nextId_;
	++nextId_;

	Entry entry{};
	entry.id = id;
	entry.name = name;               // 覗き窓から実体へコピーする
	entry.handler = std::move(handler);

	entries_.push_back(std::move(entry));

	return id;
}

// ════════════════════════════════════════════════════════════════════
// 解除する
//   ここでは印を付けるだけ
// ════════════════════════════════════════════════════════════════════
void EventBus::Unsubscribe(uint32_t id) {

	if (id == 0) {
		return;
	}

	for (Entry& entry : entries_) {
		if (entry.id == id) {
			entry.isRemoved = true;
			return;   // 番号は一意なので、見つかった時点で終わり
		}
	}
}

// ════════════════════════════════════════════════════════════════════
// 配る
// ════════════════════════════════════════════════════════════════════
void EventBus::Send(const GameEvent& event) {

	//   配っている最中に登録が増えることがあるので、先に数を控える
	//     このフレームに登録された聞き役は、次から届く
	const size_t count = entries_.size();

	for (size_t i = 0; i < count; ++i) {

		if (entries_[i].isRemoved || entries_[i].name != event.name) {
			continue;
		}

		// ────────────────────────────────────────────────────────
		// 処理をコピーしてから呼ぶ
		//   呼んだ先で新しい登録が増えると、entries_ が引っ越す
		//   すると、いま呼んでいる最中の処理そのものが別の場所へ移り、
		//   実行中のコードが解放済みの領域を指すことになる
		// ────────────────────────────────────────────────────────
		Handler handler = entries_[i].handler;

		handler(event);
	}
}

// ════════════════════════════════════════════════════════════════════
// 印が付いたものを取り除く
//   配り終わったあとに呼ぶ
// ════════════════════════════════════════════════════════════════════
void EventBus::RemoveMarked() {

	std::erase_if(entries_, [](const Entry& entry) {
		return entry.isRemoved;
		});
}