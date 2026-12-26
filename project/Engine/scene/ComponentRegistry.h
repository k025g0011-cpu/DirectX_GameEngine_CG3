#pragma once

#include <functional>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

// テンプレートの中で AddComponent<T>() を呼ぶので、実体が必要
//   Component.h もこれ経由で入る
#include "GameObject.h"

// ════════════════════════════════════════════════════════════════════
// コンポーネントの型を、名前で引けるようにする一覧
//   「名前」と「その型を1個付ける関数」の対応表
//
//   なぜ要るか
//     C++ には実行時に型を調べる仕組みが無いので、
//     "Lifetime" という文字列から Lifetime 型を作ることができない
//       → 型ごとに「作る関数」を先に用意しておき、名前と並べておく
//
//   何に使うか
//     ・インスペクタの「コンポーネントを追加」
//     ・シーンの保存と読み込み（保存できるのは名前だけなので、
//       読み込むときに名前から型を復元する必要がある）
//
//   登録は Framework が起動時に1回だけ行う
//     静的初期化による自動登録にしない理由
//       ・登録の順番が保証されず、追いかけにくい
//       ・誰からも呼ばれないと、リンカに消されることがある
//       ・たいていマクロが必要になる
// ════════════════════════════════════════════════════════════════════
class ComponentRegistry {
public:
	/// <summary>登録された型1つぶん</summary>
	struct Entry {
		// インスペクタに出る名前
		//   Component::GetTypeName() と同じ文字列にすること
		std::string typeName;

		// その型を1個作って GameObject に付け、作ったものを返す
		std::function<Component* (GameObject&)> create;
	};

	/// <summary>型を1つ登録する</summary>
	///   T は Component の派生で、引数なしで作れること
	/// <param name="typeName">GetTypeName() が返すのと同じ文字列</param>
	template <class T>
	void Register(const std::string& typeName);

	/// <summary>登録されている型の一覧（読み取り専用）</summary>
	std::span<const Entry> GetEntries() const { return entries_; }

	/// <summary>名前から1個作って付ける</summary>
	///   見つからなければ nullptr（登録し忘れ・名前の打ち間違い）
	Component* Create(const std::string& typeName, GameObject& owner) const;

private:
	// 登録順にそのまま並ぶ。インスペクタにもこの順で出る
	std::vector<Entry> entries_;
};

// ════════════════════════════════════════════════════════════════════
// テンプレートの実装
//   使われた時点でコンパイルされるので、ヘッダに置く
// ════════════════════════════════════════════════════════════════════
template <class T>
void ComponentRegistry::Register(const std::string& typeName) {

	static_assert(std::is_base_of_v<Component, T>,
		"Register<T> : T must derive from Component");

	//   引数が必要な型（MeshRenderer など）はここで弾かれる
	//     何を渡すかを一覧側が決められないため
	static_assert(std::is_default_constructible_v<T>,
		"Register<T> : T must be creatable with no arguments");

	Entry entry{};
	entry.typeName = typeName;

	//   T をラムダの中に閉じ込める
	//     このラムダが作られた時点で T は確定しているので、
	//     以後は「GameObject を受け取って Component* を返す関数」として扱える
	entry.create = [](GameObject& owner) -> Component* {
		return owner.AddComponent<T>();
		};

	entries_.push_back(std::move(entry));
}