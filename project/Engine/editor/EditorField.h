#pragma once

#ifdef USE_IMGUI

#include <cstdio>
#include <string>

#include "externals/imgui/imgui.h"

// ════════════════════════════════════════════════════════════════════
// インスペクタでよく使う入力欄
//   同じ手順が何枚ものコンポーネントに並ぶので、ここにまとめる
//
//   inline を付ける理由
//     ヘッダに関数の中身を書くと、読み込んだ .cpp の数だけ実体ができる
//     inline は「同じものが複数あってよい」とリンカに伝える印
// ════════════════════════════════════════════════════════════════════
namespace EditorField {

	/// <summary>std::string を入力欄で編集する</summary>
	///   ImGui は std::string を知らないので、固定長の入れ物を経由する
	/// <returns>書き換えられたら true</returns>
	inline bool InputText(const char* label, std::string& text) {

		//   128 文字を超える名前は扱わない
		char buffer[128];

		//   snprintf は、入りきらなければ勝手に切ってくれる（あふれない）
		std::snprintf(buffer, sizeof(buffer), "%s", text.c_str());

		if (!ImGui::InputText(label, buffer, sizeof(buffer))) {
			return false;
		}

		text = buffer;
		return true;
	}

	/// <summary>入力を終えたときだけ true を返す版</summary>
	///   読み込みのような重い処理・失敗しうる処理を繋ぐときに使う
	///   ふつうの InputText は1文字打つたびに true を返すので、
	///   打ちかけの文字列でファイルを読みに行ってしまう
	/// <returns>Enter を押した、または入力欄から離れた瞬間だけ true</returns>
	inline bool InputTextCommitted(const char* label, std::string& text) {

		char buffer[128];
		std::snprintf(buffer, sizeof(buffer), "%s", text.c_str());

		//   打っている最中も書き戻す
		//     戻さないと、次のフレームで buffer が作り直されて入力が消える
		if (ImGui::InputText(label, buffer, sizeof(buffer))) {
			text = buffer;
		}

		//   確定した瞬間だけ true
		return ImGui::IsItemDeactivatedAfterEdit();
	}

}   // namespace EditorField

#endif