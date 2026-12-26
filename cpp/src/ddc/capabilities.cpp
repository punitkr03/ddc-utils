#include "ddc/capabilities.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <optional>

namespace ddc {
namespace {

std::optional<std::string> extract_section(std::string_view text, std::string_view key) {
    std::size_t pos = 0;
    while (pos < text.size()) {
        const auto found = text.find(key, pos);
        if (found == std::string_view::npos) {
            return std::nullopt;
        }
        const bool start_ok = (found == 0 || !std::isalnum(static_cast<unsigned char>(text[found - 1])));
        const std::size_t after = found + key.size();
        if (start_ok && after < text.size() && text[after] == '(') {
            int depth = 0;
            std::size_t i = after;
            for (; i < text.size(); ++i) {
                if (text[i] == '(') {
                    ++depth;
                } else if (text[i] == ')') {
                    --depth;
                    if (depth == 0) {
                        return std::string(text.substr(after + 1, i - after - 1));
                    }
                }
            }
            return std::string(text.substr(after + 1));
        }
        pos = after;
    }
    return std::nullopt;
}

bool parse_hex_token(std::string_view tok, std::uint16_t& out) {
    if (tok.empty()) {
        return false;
    }
    std::string buf(tok);
    char* end = nullptr;
    const unsigned long val = std::strtoul(buf.c_str(), &end, 16);
    if (end == buf.c_str() || *end != '\0' || val > 0xFFFF) {
        return false;
    }
    out = static_cast<std::uint16_t>(val);
    return true;
}

std::vector<std::uint16_t> parse_hex_list(std::string_view text) {
    std::vector<std::uint16_t> out;
    std::size_t i = 0;
    while (i < text.size()) {
        while (i < text.size() && std::isspace(static_cast<unsigned char>(text[i]))) {
            ++i;
        }
        const std::size_t start = i;
        while (i < text.size() && !std::isspace(static_cast<unsigned char>(text[i]))) {
            ++i;
        }
        std::uint16_t val = 0;
        if (parse_hex_token(text.substr(start, i - start), val)) {
            out.push_back(val);
        }
    }
    return out;
}

}

bool Capabilities::supports_vcp(std::uint8_t code) const {
    return vcp_features.find(code) != vcp_features.end();
}

bool Capabilities::supports_command(std::uint8_t opcode) const {
    return std::find(commands.begin(), commands.end(), opcode) != commands.end();
}

Capabilities parse_capabilities(std::string_view raw) {
    Capabilities caps;
    caps.raw = std::string(raw);

    if (const auto model = extract_section(raw, "model")) {
        caps.model = *model;
    }
    if (const auto ver = extract_section(raw, "mccs_ver")) {
        caps.mccs_version = *ver;
    }
    if (const auto cmds = extract_section(raw, "cmds")) {
        for (std::uint16_t v : parse_hex_list(*cmds)) {
            if (v <= 0xFF) {
                caps.commands.push_back(static_cast<std::uint8_t>(v));
            }
        }
    }
    if (const auto vcp = extract_section(raw, "vcp")) {
        std::size_t i = 0;
        while (i < vcp->size()) {
            while (i < vcp->size() && std::isspace(static_cast<unsigned char>((*vcp)[i]))) {
                ++i;
            }
            if (i >= vcp->size()) {
                break;
            }
            const std::size_t start = i;
            while (i < vcp->size() &&
                   !std::isspace(static_cast<unsigned char>((*vcp)[i])) &&
                   (*vcp)[i] != '(') {
                ++i;
            }
            std::uint16_t code = 0;
            const bool valid_code = parse_hex_token(std::string_view(*vcp).substr(start, i - start), code) && code <= 0xFF;

            std::vector<std::uint16_t> values;
            while (i < vcp->size() && std::isspace(static_cast<unsigned char>((*vcp)[i]))) {
                ++i;
            }
            if (i < vcp->size() && (*vcp)[i] == '(') {
                const std::size_t open = i;
                int depth = 0;
                while (i < vcp->size()) {
                    if ((*vcp)[i] == '(') {
                        ++depth;
                    } else if ((*vcp)[i] == ')') {
                        --depth;
                        if (depth == 0) {
                            break;
                        }
                    }
                    ++i;
                }
                if (i > open + 1) {
                    values = parse_hex_list(std::string_view(*vcp).substr(open + 1, i - open - 1));
                }
                if (i < vcp->size()) {
                    ++i;
                }
            }
            if (valid_code) {
                caps.vcp_features[static_cast<std::uint8_t>(code)] = std::move(values);
            }
        }
    }

    return caps;
}

const char* vcp_feature_name(std::uint8_t code) {
    switch (code) {
        case 0x02: return "New control value";
        case 0x04: return "Restore factory defaults";
        case 0x05: return "Restore brightness/contrast defaults";
        case 0x08: return "Restore color defaults";
        case 0x0B: return "Color temperature increment";
        case 0x0C: return "Color temperature request";
        case 0x10: return "Brightness";
        case 0x12: return "Contrast";
        case 0x14: return "Select color preset";
        case 0x16: return "Video gain: Red";
        case 0x18: return "Video gain: Green";
        case 0x1A: return "Video gain: Blue";
        case 0x60: return "Input Source";
        case 0x62: return "Audio speaker volume";
        case 0x8D: return "Audio Mute";
        case 0xAC: return "Horizontal frequency";
        case 0xAE: return "Vertical frequency";
        case 0xB6: return "Display technology type";
        case 0xC6: return "Application enable key";
        case 0xC8: return "Display controller type";
        case 0xC9: return "Display firmware level";
        case 0xD6: return "Power mode";
        case 0xDF: return "VCP version";
        default:   return "Unknown feature";
    }
}

const char* input_source_name(std::uint16_t value) {
    switch (value) {
        case 0x01: return "VGA-1";
        case 0x02: return "VGA-2";
        case 0x03: return "DVI-1";
        case 0x04: return "DVI-2";
        case 0x0F: return "DisplayPort-1";
        case 0x10: return "DisplayPort-2";
        case 0x11: return "HDMI-1";
        case 0x12: return "HDMI-2";
        default:   return "Unknown";
    }
}

const char* color_preset_name(std::uint16_t value) {
    switch (value) {
        case 0x01: return "sRGB";
        case 0x04: return "5000 K";
        case 0x05: return "6500 K";
        case 0x06: return "7500 K";
        case 0x07: return "8200 K";
        case 0x08: return "9300 K";
        case 0x0A: return "11500 K";
        case 0x0B: return "User 1";
        case 0x0C: return "User 2";
        default:   return "Preset";
    }
}

const char* mute_state_name(std::uint16_t value) {
    if (value == 0x01) {
        return "on";
    }
    if (value == 0x02) {
        return "off";
    }
    return "unknown";
}

}
