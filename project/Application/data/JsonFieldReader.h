#pragma once
#include <limits>
#include <string>

#include "externals/nlohmann/json.hpp"

// JSON のオブジェクト 1 つから、型と範囲を確かめながら項目を読む道具。
// 分けた理由: 調整値のファイル(ボス、プレイヤーなど)を読む処理が、どれも「無い・型が違う・範囲外なら、場所つきで終了する」を
// 同じ形で書いていた。その共通の部分を 1 か所にまとめ、読み込みの本体は「どの項目を、どの範囲で読むか」だけにするため。
// 読めなかったときは、探したファイルと「どの項目が、どう悪いか」を表示して、アプリを終了する(壊れた調整値で、黙って進まないため)。
// 注意: 持っているのは、元の JSON への参照。元の JSON が生きている間だけ使うこと(読み込みの関数の中で使い切る)。
class JsonFieldReader {
public:
    // object: 読むオブジェクト(オブジェクトでなければ、終了する)。where: エラー表示に出す、いまの場所("phases[1]" など)。
    // filePath: エラー表示に出す、読んでいるファイルの場所。label: エラー表示に出す、何のファイルか("boss balance" など)
    JsonFieldReader(const nlohmann::json& object, const std::string& where, const std::string& filePath, const std::string& label);

    // 数値の項目を読む。無い、数値でない、範囲(minValue 以上、maxValue 以下)の外のときは、終了する
    float Float(const char* key, float minValue, float maxValue = std::numeric_limits<float>::max()) const;
    // 0 より大きい数値の項目を読む(割り算の分母や、速さなど、0 では成り立たない値用)
    float PositiveFloat(const char* key) const;
    // 省略できる数値の項目。省略したときは fallback を返す(書くときは、Float と同じ検証)
    float FloatOr(const char* key, float minValue, float fallback) const;

    // 整数の項目を読む。無い、整数でない、minValue より小さいときは、終了する
    int Int(const char* key, int minValue) const;
    // 省略できる整数の項目
    int IntOr(const char* key, int minValue, int fallback) const;

    // 文字列の項目を読む。無い、文字列でないときは、終了する
    std::string String(const char* key) const;

    // 配列の項目を返す。無い、配列でないときは、終了する(要素の読み方は、呼び出し側が決める)
    const nlohmann::json& Array(const char* key) const;

    // 子のオブジェクトの項目を読む読み手を返す。無い、オブジェクトでないときは、終了する
    JsonFieldReader Object(const char* key) const;

    // 項目 key が書かれているか
    bool Has(const char* key) const { return object_->contains(key); }
    // 元の JSON(配列の項目など、この道具で読めないものを、呼び出し側が読むため)
    const nlohmann::json& Json() const { return *object_; }
    // いまの場所に、項目名をつなげた文字("phases[1].enterHpRatio" など)
    std::string Path(const char* key) const { return where_ + "." + key; }

    // 理由つきで終了する(読み手が持つ場所とファイルを、一緒に表示する)
    [[noreturn]] void Fail(const std::string& reason) const;

private:
    const nlohmann::json* object_;
    std::string where_;
    std::string filePath_;
    std::string label_;
};
