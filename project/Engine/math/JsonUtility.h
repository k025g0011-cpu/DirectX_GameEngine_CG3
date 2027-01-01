#pragma once

#include "JsonFwd.h"
#include "MathUtility.h"

// ════════════════════════════════════════════════════════════════════
// 自作の型と Json を行き来させる
//   Vector3 を書き出す手順が何十箇所にも並ぶので、ここにまとめる
//
//   読むときに既定値を渡す形にしてある
//     古いファイルに新しい項目が無くても、今の値が残るだけで落ちない
//     nlohmann の value() と同じ考え方
// ════════════════════════════════════════════════════════════════════
namespace JsonUtility {

	// ───── 書き出す（[x, y, z] の配列になる） ─────
	void Write(Json& out, const char* key, const Vector2& value);
	void Write(Json& out, const char* key, const Vector3& value);
	void Write(Json& out, const char* key, const Vector4& value);
	void Write(Json& out, const char* key, const Quaternion& value);

	// ───── 読み戻す（無ければ fallback をそのまま返す） ─────
	Vector2    Read(const Json& in, const char* key, const Vector2& fallback);
	Vector3    Read(const Json& in, const char* key, const Vector3& fallback);
	Vector4    Read(const Json& in, const char* key, const Vector4& fallback);
	Quaternion Read(const Json& in, const char* key, const Quaternion& fallback);

	// ───── Transform まるごと ─────
	void WriteTransform(Json& out, const Transform& transform);
	void ReadTransform(const Json& in, Transform& transform);

}   // namespace JsonUtility