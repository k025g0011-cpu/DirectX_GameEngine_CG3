#include "JsonUtility.h"

//   ここで初めて中身が要る
#include "externals/nlohmann/json.hpp"

namespace {

	// ════════════════════════════════════════════════════════════════
	// 配列の i 番目を float として読む
	//   数でなければ既定値。壊れたファイルでも落ちない
	// ════════════════════════════════════════════════════════════════
	float ReadFloat(const Json& array, size_t index, float fallback) {

		if (index >= array.size() || !array[index].is_number()) {
			return fallback;
		}

		return array[index].get<float>();
	}

	// ════════════════════════════════════════════════════════════════
	// その名前が「数の配列」として入っているか
	//   違っていれば読まずに既定値へ戻す
	// ════════════════════════════════════════════════════════════════
	bool HasArray(const Json& in, const char* key, size_t minSize) {
		return in.contains(key) && in[key].is_array() && in[key].size() >= minSize;
	}

}   // namespace

// ════════════════════════════════════════════════════════════════════
// 書き出す
// ════════════════════════════════════════════════════════════════════
void JsonUtility::Write(Json& out, const char* key, const Vector2& value) {
	out[key] = { value.x, value.y };
}

void JsonUtility::Write(Json& out, const char* key, const Vector3& value) {
	out[key] = { value.x, value.y, value.z };
}

void JsonUtility::Write(Json& out, const char* key, const Vector4& value) {
	out[key] = { value.x, value.y, value.z, value.w };
}

void JsonUtility::Write(Json& out, const char* key, const Quaternion& value) {
	out[key] = { value.x, value.y, value.z, value.w };
}

// ════════════════════════════════════════════════════════════════════
// 読み戻す
// ════════════════════════════════════════════════════════════════════
Vector2 JsonUtility::Read(const Json& in, const char* key, const Vector2& fallback) {

	if (!HasArray(in, key, 2)) {
		return fallback;
	}

	const Json& item = in[key];

	return { ReadFloat(item, 0, fallback.x), ReadFloat(item, 1, fallback.y) };
}

Vector3 JsonUtility::Read(const Json& in, const char* key, const Vector3& fallback) {

	if (!HasArray(in, key, 3)) {
		return fallback;
	}

	const Json& item = in[key];

	return {
		ReadFloat(item, 0, fallback.x),
		ReadFloat(item, 1, fallback.y),
		ReadFloat(item, 2, fallback.z),
	};
}

Vector4 JsonUtility::Read(const Json& in, const char* key, const Vector4& fallback) {

	if (!HasArray(in, key, 4)) {
		return fallback;
	}

	const Json& item = in[key];

	return {
		ReadFloat(item, 0, fallback.x),
		ReadFloat(item, 1, fallback.y),
		ReadFloat(item, 2, fallback.z),
		ReadFloat(item, 3, fallback.w),
	};
}

Quaternion JsonUtility::Read(const Json& in, const char* key, const Quaternion& fallback) {

	if (!HasArray(in, key, 4)) {
		return fallback;
	}

	const Json& item = in[key];

	return {
		ReadFloat(item, 0, fallback.x),
		ReadFloat(item, 1, fallback.y),
		ReadFloat(item, 2, fallback.z),
		ReadFloat(item, 3, fallback.w),
	};
}

// ════════════════════════════════════════════════════════════════════
// Transform まるごと
//   3つとも同じ扱いなので、呼ぶ側が毎回3行書かずに済むようにする
// ════════════════════════════════════════════════════════════════════
void JsonUtility::WriteTransform(Json& out, const Transform& transform) {

	Write(out, "translate", transform.translate);
	Write(out, "rotate", transform.rotate);
	Write(out, "scale", transform.scale);
}

void JsonUtility::ReadTransform(const Json& in, Transform& transform) {

	transform.translate = Read(in, "translate", transform.translate);
	transform.rotate = Read(in, "rotate", transform.rotate);
	transform.scale = Read(in, "scale", transform.scale);
}