#include "json.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>

bool JsonValue::isWholeNumber() const {
    if (type != JsonType::Number) {
        return false;
    }
    if (number != std::floor(number)) {
        return false;
    }
    return std::fabs(number) < 1e15;
}

const JsonValue* JsonValue::find(const std::string& key) const {
    for (size_t i = 0; i < members.size(); i++) {
        if (members[i].first == key) {
            return &members[i].second;
        }
    }
    return nullptr;
}

void JsonValue::add(const std::string& key, const JsonValue& value) {
    members.push_back(std::make_pair(key, value));
}

void JsonValue::push(const JsonValue& value) {
    items.push_back(value);
}

JsonValue makeJsonNull() {
    return JsonValue();
}

JsonValue makeJsonBool(bool value) {
    JsonValue result;
    result.type = JsonType::Bool;
    result.boolean = value;
    return result;
}

JsonValue makeJsonNumber(double value) {
    JsonValue result;
    result.type = JsonType::Number;
    result.number = value;
    return result;
}

JsonValue makeJsonString(const std::string& value) {
    JsonValue result;
    result.type = JsonType::String;
    result.text = value;
    return result;
}

JsonValue makeJsonArray() {
    JsonValue result;
    result.type = JsonType::Array;
    return result;
}

JsonValue makeJsonObject() {
    JsonValue result;
    result.type = JsonType::Object;
    return result;
}

JsonValue makeJsonIntArray(const std::vector<int>& values) {
    JsonValue result = makeJsonArray();
    for (size_t i = 0; i < values.size(); i++) {
        result.push(makeJsonNumber(values[i]));
    }
    return result;
}

JsonValue makeJsonStringArray(const std::vector<std::string>& values) {
    JsonValue result = makeJsonArray();
    for (size_t i = 0; i < values.size(); i++) {
        result.push(makeJsonString(values[i]));
    }
    return result;
}

namespace {

class JsonParser {
public:
    explicit JsonParser(const std::string& input) : text(input), position(0), depth(0) {}

    bool parse(JsonValue& output, std::string& error) {
        skipSpaces();
        if (!parseValue(output)) {
            error = errorText;
            return false;
        }
        skipSpaces();
        if (position != text.size()) {
            error = "extra text after the JSON value at position " + std::to_string(position);
            return false;
        }
        return true;
    }

private:
    const std::string& text;
    size_t position;
    int depth;
    std::string errorText;

    bool fail(const std::string& message) {
        errorText = message + " at position " + std::to_string(position);
        return false;
    }

    void skipSpaces() {
        while (position < text.size()) {
            char c = text[position];
            if (c == ' ' || c == '\n' || c == '\r' || c == '\t') {
                position++;
            } else {
                break;
            }
        }
    }

    bool matchWord(const std::string& word) {
        if (text.compare(position, word.size(), word) == 0) {
            position += word.size();
            return true;
        }
        return false;
    }

    bool parseValue(JsonValue& output) {
        if (position >= text.size()) {
            return fail("unexpected end of input");
        }
        char c = text[position];
        if (c == '{') {
            return parseObject(output);
        }
        if (c == '[') {
            return parseArray(output);
        }
        if (c == '"') {
            std::string value;
            if (!parseString(value)) {
                return false;
            }
            output = makeJsonString(value);
            return true;
        }
        if (c == 't') {
            if (!matchWord("true")) {
                return fail("bad word");
            }
            output = makeJsonBool(true);
            return true;
        }
        if (c == 'f') {
            if (!matchWord("false")) {
                return fail("bad word");
            }
            output = makeJsonBool(false);
            return true;
        }
        if (c == 'n') {
            if (!matchWord("null")) {
                return fail("bad word");
            }
            output = makeJsonNull();
            return true;
        }
        return parseNumber(output);
    }

    bool parseNumber(JsonValue& output) {
        size_t start = position;
        if (position < text.size() && (text[position] == '-' || text[position] == '+')) {
            position++;
        }
        while (position < text.size()) {
            char c = text[position];
            bool isNumberChar = (c >= '0' && c <= '9') || c == '.' || c == 'e' || c == 'E' || c == '-' || c == '+';
            if (!isNumberChar) {
                break;
            }
            position++;
        }
        if (position == start) {
            return fail("unexpected character");
        }
        std::string piece = text.substr(start, position - start);
        char* endPointer = nullptr;
        double value = std::strtod(piece.c_str(), &endPointer);
        if (endPointer == piece.c_str() || *endPointer != '\0') {
            position = start;
            return fail("bad number");
        }
        output = makeJsonNumber(value);
        return true;
    }

    void appendUtf8(std::string& target, unsigned int code) {
        if (code < 0x80) {
            target += (char)code;
        } else if (code < 0x800) {
            target += (char)(0xC0 | (code >> 6));
            target += (char)(0x80 | (code & 0x3F));
        } else {
            target += (char)(0xE0 | (code >> 12));
            target += (char)(0x80 | ((code >> 6) & 0x3F));
            target += (char)(0x80 | (code & 0x3F));
        }
    }

    bool parseString(std::string& output) {
        position++;
        output.clear();
        while (position < text.size()) {
            char c = text[position];
            if (c == '"') {
                position++;
                return true;
            }
            if (c == '\\') {
                position++;
                if (position >= text.size()) {
                    return fail("bad escape");
                }
                char e = text[position];
                if (e == 'n') {
                    output += '\n';
                } else if (e == 't') {
                    output += '\t';
                } else if (e == 'r') {
                    output += '\r';
                } else if (e == 'b') {
                    output += '\b';
                } else if (e == 'f') {
                    output += '\f';
                } else if (e == '"' || e == '\\' || e == '/') {
                    output += e;
                } else if (e == 'u') {
                    if (position + 4 >= text.size()) {
                        return fail("bad unicode escape");
                    }
                    std::string digits = text.substr(position + 1, 4);
                    unsigned int code = (unsigned int)std::strtoul(digits.c_str(), nullptr, 16);
                    appendUtf8(output, code);
                    position += 4;
                } else {
                    return fail("bad escape");
                }
                position++;
            } else {
                output += c;
                position++;
            }
        }
        return fail("string is not closed");
    }

    bool parseArray(JsonValue& output) {
        depth++;
        if (depth > 200) {
            return fail("nesting is too deep");
        }
        position++;
        output = makeJsonArray();
        skipSpaces();
        if (position < text.size() && text[position] == ']') {
            position++;
            depth--;
            return true;
        }
        while (true) {
            skipSpaces();
            JsonValue item;
            if (!parseValue(item)) {
                return false;
            }
            output.push(item);
            skipSpaces();
            if (position >= text.size()) {
                return fail("array is not closed");
            }
            if (text[position] == ',') {
                position++;
                continue;
            }
            if (text[position] == ']') {
                position++;
                depth--;
                return true;
            }
            return fail("expected , or ]");
        }
    }

    bool parseObject(JsonValue& output) {
        depth++;
        if (depth > 200) {
            return fail("nesting is too deep");
        }
        position++;
        output = makeJsonObject();
        skipSpaces();
        if (position < text.size() && text[position] == '}') {
            position++;
            depth--;
            return true;
        }
        while (true) {
            skipSpaces();
            if (position >= text.size() || text[position] != '"') {
                return fail("expected a key");
            }
            std::string key;
            if (!parseString(key)) {
                return false;
            }
            skipSpaces();
            if (position >= text.size() || text[position] != ':') {
                return fail("expected :");
            }
            position++;
            skipSpaces();
            JsonValue item;
            if (!parseValue(item)) {
                return false;
            }
            output.add(key, item);
            skipSpaces();
            if (position >= text.size()) {
                return fail("object is not closed");
            }
            if (text[position] == ',') {
                position++;
                continue;
            }
            if (text[position] == '}') {
                position++;
                depth--;
                return true;
            }
            return fail("expected , or }");
        }
    }
};

void dumpString(const std::string& value, std::string& out) {
    out += '"';
    for (size_t i = 0; i < value.size(); i++) {
        unsigned char c = (unsigned char)value[i];
        if (c == '"') {
            out += "\\\"";
        } else if (c == '\\') {
            out += "\\\\";
        } else if (c == '\n') {
            out += "\\n";
        } else if (c == '\t') {
            out += "\\t";
        } else if (c == '\r') {
            out += "\\r";
        } else if (c < 0x20) {
            char buffer[8];
            std::snprintf(buffer, sizeof(buffer), "\\u%04x", c);
            out += buffer;
        } else {
            out += (char)c;
        }
    }
    out += '"';
}

void dumpValue(const JsonValue& value, std::string& out) {
    if (value.type == JsonType::Null) {
        out += "null";
    } else if (value.type == JsonType::Bool) {
        out += value.boolean ? "true" : "false";
    } else if (value.type == JsonType::Number) {
        if (value.isWholeNumber()) {
            out += std::to_string((long long)value.number);
        } else {
            char buffer[40];
            std::snprintf(buffer, sizeof(buffer), "%.15g", value.number);
            out += buffer;
        }
    } else if (value.type == JsonType::String) {
        dumpString(value.text, out);
    } else if (value.type == JsonType::Array) {
        out += '[';
        for (size_t i = 0; i < value.items.size(); i++) {
            if (i > 0) {
                out += ',';
            }
            dumpValue(value.items[i], out);
        }
        out += ']';
    } else {
        out += '{';
        for (size_t i = 0; i < value.members.size(); i++) {
            if (i > 0) {
                out += ',';
            }
            dumpString(value.members[i].first, out);
            out += ':';
            dumpValue(value.members[i].second, out);
        }
        out += '}';
    }
}

}

bool parseJson(const std::string& text, JsonValue& output, std::string& error) {
    JsonParser parser(text);
    return parser.parse(output, error);
}

std::string dumpJson(const JsonValue& value) {
    std::string out;
    dumpValue(value, out);
    return out;
}
