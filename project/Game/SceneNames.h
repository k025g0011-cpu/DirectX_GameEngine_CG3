#pragma once

// ════════════════════════════════════════════════════════════════════
// シーンの名前
//   生の文字列を直接書くと、打ち間違いが実行時まで分からない
//     "GAME" を "Game" と書いても、コンパイルは通ってしまう
//   定数にしておけば、その場でコンパイルエラーになる
// ════════════════════════════════════════════════════════════════════
namespace SceneName {

	constexpr const char* kTitle = "TITLE";
	constexpr const char* kGame = "GAME";
	constexpr const char* kResult = "RESULT";

}   // namespace SceneName