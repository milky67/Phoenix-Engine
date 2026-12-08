#include "phoenix/core/Json.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace phx {

const Json Json::kNull{};

bool Json::asBool(bool fallback) const {
    if (const auto* v = std::get_if<bool>(&m_value)) return *v;
    if (const auto* n = std::get_if<double>(&m_value)) return *n != 0.0;
    return fallback;
}

double Json::asNumber(double fallback) const {
    if (const auto* v = std::get_if<double>(&m_value)) return *v;
    if (const auto* b = std::get_if<bool>(&m_value)) return *b ? 1.0 : 0.0;
    return fallback;
}

f32 Json::asFloat(f32 fallback) const { return static_cast<f32>(asNumber(fallback)); }
i32 Json::asInt(i32 fallback) const { return static_cast<i32>(asNumber(fallback)); }

std::string Json::asString(std::string fallback) const {
    if (const auto* v = std::get_if<std::string>(&m_value)) return *v;
    return fallback;
}

const Json& Json::operator[](std::string_view key) const {
    const auto* obj = std::get_if<Object>(&m_value);
    if (!obj) return kNull;
    const auto it = obj->find(key);
    return it == obj->end() ? kNull : it->second;
}

Json& Json::operator[](std::string_view key) {
    auto* obj = std::get_if<Object>(&m_value);
    if (!obj) {
        m_value = Object{};
        obj = std::get_if<Object>(&m_value);
    }
    return (*obj)[std::string(key)];
}

const Json& Json::at(usize index) const {
    const auto* arr = std::get_if<Array>(&m_value);
    if (!arr || index >= arr->size()) return kNull;
    return (*arr)[index];
}

usize Json::size() const {
    if (const auto* arr = std::get_if<Array>(&m_value)) return arr->size();
    if (const auto* obj = std::get_if<Object>(&m_value)) return obj->size();
    return 0;
}

void Json::push(Json value) {
    if (!isArray()) m_value = Array{};
    std::get<Array>(m_value).push_back(std::move(value));
}

bool Json::contains(std::string_view key) const {
    const auto* obj = std::get_if<Object>(&m_value);
    return obj && obj->find(key) != obj->end();
}

// ---------------------------------------------------------------------------
// Parser
// ---------------------------------------------------------------------------
namespace {

class Parser {
public:
    Parser(std::string_view text, std::string* error) : m_text(text), m_error(error) {}

    std::optional<Json> parseDocument() {
        skipWhitespace();
        auto value = parseValue();
        if (!value) return std::nullopt;
        skipWhitespace();
        if (m_pos != m_text.size()) {
            fail("trailing characters after JSON document");
            return std::nullopt;
        }
        return value;
    }

private:
    bool fail(const std::string& message) {
        if (m_error && m_error->empty()) {
            usize line = 1, col = 1;
            for (usize i = 0; i < m_pos && i < m_text.size(); ++i) {
                if (m_text[i] == '\n') {
                    ++line;
                    col = 1;
                } else {
                    ++col;
                }
            }
            std::ostringstream os;
            os << message << " at line " << line << ", column " << col;
            *m_error = os.str();
        }
        return false;
    }

    void skipWhitespace() {
        while (m_pos < m_text.size()) {
            const char c = m_text[m_pos];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r')
                ++m_pos;
            else
                break;
        }
    }

    bool consume(char expected) {
        if (m_pos < m_text.size() && m_text[m_pos] == expected) {
            ++m_pos;
            return true;
        }
        return false;
    }

    std::optional<Json> parseValue() {
        if (m_pos >= m_text.size()) {
            fail("unexpected end of input");
            return std::nullopt;
        }
        switch (m_text[m_pos]) {
            case '{': return parseObject();
            case '[': return parseArray();
            case '"': {
                auto s = parseString();
                if (!s) return std::nullopt;
                return Json(std::move(*s));
            }
            case 't':
                if (m_text.substr(m_pos, 4) == "true") {
                    m_pos += 4;
                    return Json(true);
                }
                break;
            case 'f':
                if (m_text.substr(m_pos, 5) == "false") {
                    m_pos += 5;
                    return Json(false);
                }
                break;
            case 'n':
                if (m_text.substr(m_pos, 4) == "null") {
                    m_pos += 4;
                    return Json();
                }
                break;
            default: break;
        }
        if (m_text[m_pos] == '-' || (m_text[m_pos] >= '0' && m_text[m_pos] <= '9')) {
            return parseNumber();
        }
        fail("unexpected character");
        return std::nullopt;
    }

    std::optional<Json> parseObject() {
        consume('{');
        Json::Object object;
        skipWhitespace();
        if (consume('}')) return Json(std::move(object));
        while (true) {
            skipWhitespace();
            auto key = parseString();
            if (!key) return std::nullopt;
            skipWhitespace();
            if (!consume(':')) {
                fail("expected ':'");
                return std::nullopt;
            }
            skipWhitespace();
            auto value = parseValue();
            if (!value) return std::nullopt;
            object.emplace(std::move(*key), std::move(*value));
            skipWhitespace();
            if (consume('}')) break;
            if (!consume(',')) {
                fail("expected ',' or '}'");
                return std::nullopt;
            }
        }
        return Json(std::move(object));
    }

    std::optional<Json> parseArray() {
        consume('[');
        Json::Array array;
        skipWhitespace();
        if (consume(']')) return Json(std::move(array));
        while (true) {
            skipWhitespace();
            auto value = parseValue();
            if (!value) return std::nullopt;
            array.push_back(std::move(*value));
            skipWhitespace();
            if (consume(']')) break;
            if (!consume(',')) {
                fail("expected ',' or ']'");
                return std::nullopt;
            }
        }
        return Json(std::move(array));
    }

    std::optional<std::string> parseString() {
        if (!consume('"')) {
            fail("expected string");
            return std::nullopt;
        }
        std::string out;
        while (m_pos < m_text.size()) {
            const char c = m_text[m_pos++];
            if (c == '"') return out;
            if (c != '\\') {
                out.push_back(c);
                continue;
            }
            if (m_pos >= m_text.size()) break;
            const char esc = m_text[m_pos++];
            switch (esc) {
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                case 'b': out.push_back('\b'); break;
                case 'f': out.push_back('\f'); break;
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case 'u': {
                    u32 codepoint = 0;
                    for (int i = 0; i < 4; ++i) {
                        if (m_pos >= m_text.size()) {
                            fail("truncated unicode escape");
                            return std::nullopt;
                        }
                        const char h = m_text[m_pos++];
                        codepoint <<= 4;
                        if (h >= '0' && h <= '9') codepoint |= static_cast<u32>(h - '0');
                        else if (h >= 'a' && h <= 'f') codepoint |= static_cast<u32>(h - 'a' + 10);
                        else if (h >= 'A' && h <= 'F') codepoint |= static_cast<u32>(h - 'A' + 10);
                        else {
                            fail("invalid unicode escape");
                            return std::nullopt;
                        }
                    }
                    // UTF-8 encode
                    if (codepoint < 0x80) {
                        out.push_back(static_cast<char>(codepoint));
                    } else if (codepoint < 0x800) {
                        out.push_back(static_cast<char>(0xC0 | (codepoint >> 6)));
                        out.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
                    } else {
                        out.push_back(static_cast<char>(0xE0 | (codepoint >> 12)));
                        out.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
                        out.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
                    }
                    break;
                }
                default:
                    fail("invalid escape sequence");
                    return std::nullopt;
            }
        }
        fail("unterminated string");
        return std::nullopt;
    }

    std::optional<Json> parseNumber() {
        const usize start = m_pos;
        if (m_pos < m_text.size() && m_text[m_pos] == '-') ++m_pos;
        while (m_pos < m_text.size() && m_text[m_pos] >= '0' && m_text[m_pos] <= '9') ++m_pos;
        if (m_pos < m_text.size() && m_text[m_pos] == '.') {
            ++m_pos;
            while (m_pos < m_text.size() && m_text[m_pos] >= '0' && m_text[m_pos] <= '9')
                ++m_pos;
        }
        if (m_pos < m_text.size() && (m_text[m_pos] == 'e' || m_text[m_pos] == 'E')) {
            ++m_pos;
            if (m_pos < m_text.size() && (m_text[m_pos] == '+' || m_text[m_pos] == '-')) ++m_pos;
            while (m_pos < m_text.size() && m_text[m_pos] >= '0' && m_text[m_pos] <= '9')
                ++m_pos;
        }
        const std::string token(m_text.substr(start, m_pos - start));
        char* end = nullptr;
        const double value = std::strtod(token.c_str(), &end);
        if (end == token.c_str() || *end != '\0') {
            fail("invalid number");
            return std::nullopt;
        }
        return Json(value);
    }

    std::string_view m_text;
    usize m_pos = 0;
    std::string* m_error;
};

void escapeString(std::string& out, std::string_view value) {
    out.push_back('"');
    for (const char c : value) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out.push_back(c);
                }
        }
    }
    out.push_back('"');
}

} // namespace

std::optional<Json> Json::parse(std::string_view text, std::string* error) {
    Parser parser(text, error);
    return parser.parseDocument();
}

// ---------------------------------------------------------------------------
// Writer
// ---------------------------------------------------------------------------
std::string Json::dump(int indent) const {
    std::string out;
    dumpTo(out, indent, 0);
    return out;
}

void Json::dumpTo(std::string& out, int indent, int depth) const {
    const std::string pad(static_cast<usize>((indent > 0 ? indent : 0) * depth), ' ');
    const std::string innerPad(static_cast<usize>((indent > 0 ? indent : 0) * (depth + 1)), ' ');
    const char* newline = indent > 0 ? "\n" : "";
    const char* space = indent > 0 ? " " : "";

    switch (type()) {
        case Type::Null: out += "null"; break;
        case Type::Bool: out += asBool() ? "true" : "false"; break;
        case Type::Number: {
            const double v = asNumber();
            if (std::isfinite(v) && v == std::floor(v) && std::abs(v) < 1e15) {
                char buf[32];
                std::snprintf(buf, sizeof(buf), "%lld", static_cast<long long>(v));
                out += buf;
            } else {
                char buf[64];
                std::snprintf(buf, sizeof(buf), "%.9g", v);
                out += buf;
            }
            break;
        }
        case Type::String: escapeString(out, asString()); break;
        case Type::Array: {
            const auto& arr = std::get<Array>(m_value);
            if (arr.empty()) {
                out += "[]";
                break;
            }
            out += '[';
            out += newline;
            for (usize i = 0; i < arr.size(); ++i) {
                out += innerPad;
                arr[i].dumpTo(out, indent, depth + 1);
                if (i + 1 < arr.size()) out += ',';
                out += newline;
            }
            out += pad;
            out += ']';
            break;
        }
        case Type::Object: {
            const auto& obj = std::get<Object>(m_value);
            if (obj.empty()) {
                out += "{}";
                break;
            }
            out += '{';
            out += newline;
            usize i = 0;
            for (const auto& [key, value] : obj) {
                out += innerPad;
                escapeString(out, key);
                out += ':';
                out += space;
                value.dumpTo(out, indent, depth + 1);
                if (++i < obj.size()) out += ',';
                out += newline;
            }
            out += pad;
            out += '}';
            break;
        }
    }
}

} // namespace phx
