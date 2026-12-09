#include "JsonFieldReader.h"

#include <utility>

#include "AbsoluteEngine/base/AssetPath.h"

JsonFieldReader::JsonFieldReader(const nlohmann::json& object, std::string where, std::string filePath, std::string label)
    : object_(&object), where_(std::move(where)), filePath_(std::move(filePath)), label_(std::move(label)) {
    if (!object.is_object()) {
        Fail(where_ + " must be an object");
    }
}

void JsonFieldReader::Fail(const std::string& reason) const {
    AbsoluteEngine::AssetPath::ReportMissingAndExit(label_ + " is invalid (" + reason + ")", filePath_);
}

float JsonFieldReader::Float(const char* key, float minValue, float maxValue) const {
    const auto it = object_->find(key);
    if (it == object_->end() || !it->is_number()) {
        Fail(Path(key) + " must be a number");
    }
    const float value = it->get<float>();
    if (value < minValue) {
        Fail(Path(key) + " must be >= " + std::to_string(minValue));
    }
    if (value > maxValue) {
        Fail(Path(key) + " must be <= " + std::to_string(maxValue));
    }
    return value;
}

float JsonFieldReader::PositiveFloat(const char* key) const {
    const float value = Float(key, std::numeric_limits<float>::lowest()); // 型と数値かどうかは、Float で確かめる
    if (value <= 0.0f) {
        Fail(Path(key) + " must be > 0");
    }
    return value;
}

float JsonFieldReader::FloatOr(const char* key, float minValue, float fallback) const {
    return Has(key) ? Float(key, minValue) : fallback;
}

int JsonFieldReader::Int(const char* key, int minValue) const {
    const auto it = object_->find(key);
    if (it == object_->end() || !it->is_number_integer()) {
        Fail(Path(key) + " must be an integer");
    }
    const int value = it->get<int>();
    if (value < minValue) {
        Fail(Path(key) + " must be >= " + std::to_string(minValue));
    }
    return value;
}

int JsonFieldReader::IntOr(const char* key, int minValue, int fallback) const {
    return Has(key) ? Int(key, minValue) : fallback;
}

std::string JsonFieldReader::String(const char* key) const {
    const auto it = object_->find(key);
    if (it == object_->end() || !it->is_string()) {
        Fail(Path(key) + " must be a string");
    }
    return it->get<std::string>();
}

const nlohmann::json& JsonFieldReader::Array(const char* key) const {
    const auto it = object_->find(key);
    if (it == object_->end() || !it->is_array()) {
        Fail(Path(key) + " must be an array");
    }
    return *it;
}

JsonFieldReader JsonFieldReader::Object(const char* key) const {
    const auto it = object_->find(key);
    if (it == object_->end()) {
        Fail(Path(key) + " is missing");
    }
    return JsonFieldReader(*it, Path(key), filePath_, label_);
}
