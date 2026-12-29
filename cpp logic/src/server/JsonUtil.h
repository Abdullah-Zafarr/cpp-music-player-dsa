#ifndef SOUNDSPACE_JSON_UTIL_H
#define SOUNDSPACE_JSON_UTIL_H

#include <cctype>
#include <cstdlib>
#include <iomanip>
#include <sstream>
#include <string>

namespace server {

class JsonUtil {
public:
    static std::string escape(const std::string& input) {
        std::string out;
        out.reserve(input.size() + 8);
        for (size_t i = 0; i < input.size(); ++i) {
            unsigned char c = static_cast<unsigned char>(input[i]);
            switch (c) {
                case '\"': out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\b': out += "\\b"; break;
                case '\f': out += "\\f"; break;
                case '\n': out += "\\n"; break;
                case '\r': out += "\\r"; break;
                case '\t': out += "\\t"; break;
                default:
                    if (c < 0x20) {
                        char buf[8];
                        std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                        out += buf;
                    } else {
                        out += static_cast<char>(c);
                    }
            }
        }
        return out;
    }

    static std::string str(const std::string& s) {
        return "\"" + escape(s) + "\"";
    }

    static std::string num(double value, int precision = 2) {
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(precision) << value;
        return oss.str();
    }

    static std::string boolean(bool b) {
        return b ? "true" : "false";
    }

    // Minimal robust flat-JSON field extractors for REST request bodies
    static bool findKeyValueStart(const std::string& json, const std::string& key, size_t& posOut) {
        std::string pattern = "\"" + key + "\"";
        size_t pos = 0;
        while ((pos = json.find(pattern, pos)) != std::string::npos) {
            size_t afterKey = pos + pattern.size();
            while (afterKey < json.size() && std::isspace(static_cast<unsigned char>(json[afterKey]))) {
                ++afterKey;
            }
            if (afterKey < json.size() && json[afterKey] == ':') {
                size_t valStart = afterKey + 1;
                while (valStart < json.size() && std::isspace(static_cast<unsigned char>(json[valStart]))) {
                    ++valStart;
                }
                posOut = valStart;
                return true;
            }
            pos = afterKey;
        }
        return false;
    }

    static std::string getString(const std::string& json, const std::string& key, const std::string& defVal = "") {
        size_t pos = 0;
        if (!findKeyValueStart(json, key, pos)) return defVal;
        if (pos >= json.size() || json[pos] != '\"') return defVal;
        ++pos;
        std::string out;
        while (pos < json.size()) {
            char c = json[pos++];
            if (c == '\\' && pos < json.size()) {
                char esc = json[pos++];
                switch (esc) {
                    case '\"': out += '\"'; break;
                    case '\\': out += '\\'; break;
                    case '/': out += '/'; break;
                    case 'b': out += '\b'; break;
                    case 'f': out += '\f'; break;
                    case 'n': out += '\n'; break;
                    case 'r': out += '\r'; break;
                    case 't': out += '\t'; break;
                    default: out += esc; break;
                }
            } else if (c == '\"') {
                break;
            } else {
                out += c;
            }
        }
        return out;
    }

    static int getInt(const std::string& json, const std::string& key, int defVal = 0) {
        size_t pos = 0;
        if (!findKeyValueStart(json, key, pos)) return defVal;
        if (pos >= json.size()) return defVal;
        if (json[pos] == '\"') {
            std::string s = getString(json, key, "");
            return s.empty() ? defVal : std::atoi(s.c_str());
        }
        char* endPtr = nullptr;
        long val = std::strtol(json.c_str() + pos, &endPtr, 10);
        if (endPtr == json.c_str() + pos) return defVal;
        return static_cast<int>(val);
    }

    static bool getBool(const std::string& json, const std::string& key, bool defVal = false) {
        size_t pos = 0;
        if (!findKeyValueStart(json, key, pos)) return defVal;
        if (json.compare(pos, 4, "true") == 0) return true;
        if (json.compare(pos, 5, "false") == 0) return false;
        if (json[pos] == '1') return true;
        if (json[pos] == '0') return false;
        return defVal;
    }

    static bool hasKey(const std::string& json, const std::string& key) {
        size_t pos = 0;
        return findKeyValueStart(json, key, pos);
    }
};

} // namespace server

#endif // SOUNDSPACE_JSON_UTIL_H
