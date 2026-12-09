#pragma once

#include <string>
#include <utility>
#include <vector>

enum class JsonType { Null, Bool, Number, String, Array, Object };

struct JsonValue {
    JsonType type = JsonType::Null;
    bool boolean = false;
    double number = 0;
    std::string text;
    std::vector<JsonValue> items;
    std::vector<std::pair<std::string, JsonValue> > members;

    bool isNull() const { return type == JsonType::Null; }
    bool isNumber() const { return type == JsonType::Number; }
    bool isString() const { return type == JsonType::String; }
    bool isArray() const { return type == JsonType::Array; }
    bool isObject() const { return type == JsonType::Object; }
    bool isWholeNumber() const;
    const JsonValue* find(const std::string& key) const;
    void add(const std::string& key, const JsonValue& value);
    void push(const JsonValue& value);
};

JsonValue makeJsonNull();
JsonValue makeJsonBool(bool value);
JsonValue makeJsonNumber(double value);
JsonValue makeJsonString(const std::string& value);
JsonValue makeJsonArray();
JsonValue makeJsonObject();
JsonValue makeJsonIntArray(const std::vector<int>& values);
JsonValue makeJsonStringArray(const std::vector<std::string>& values);

bool parseJson(const std::string& text, JsonValue& output, std::string& error);
std::string dumpJson(const JsonValue& value);
