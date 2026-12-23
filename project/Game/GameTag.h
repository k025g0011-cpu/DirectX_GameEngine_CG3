#pragma once

// ════════════════════════════════════════════════════════════════════
// このゲームで使うタグ
//   タグは文字列なので、直接書くと打ち間違いに気づけない
//   ここに集めておけば、間違えた時点でコンパイルエラーになる
//
//   エンジン側（Engine/）には置かない
//     「Target」も「Light」もこのゲーム固有の概念で、
//     エンジンがゲームの中身を知ってはいけない
// ════════════════════════════════════════════════════════════════════
namespace GameTag {

	inline constexpr const char* kTarget = "Target";   // UV を動かす対象の球
	inline constexpr const char* kLight = "Light";    // 光源オブジェクト

}   // namespace GameTag