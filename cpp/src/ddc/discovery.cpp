#include "ddc/discovery.hpp"
#include "ddc/protocol.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iterator>
#include <unordered_set>

namespace ddc {
namespace {

constexpr std::array<std::uint8_t, 8> kEdidMagic = {
    0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00,
};

constexpr std::array<const char*, 4> kInternalPrefixes = {
    "eDP-", "LVDS-", "DSI-", "Writeback-",
};

std::string trim(std::string s) {
    const auto is_space = [](unsigned char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
    while (!s.empty() && is_space(static_cast<unsigned char>(s.front()))) {
        s.erase(s.begin());
    }
    while (!s.empty() && is_space(static_cast<unsigned char>(s.back()))) {
        s.pop_back();
    }
    return s;
}

std::string connector_short_name(const std::string& dir_name) {
    if (dir_name.rfind("card", 0) == 0) {
        const auto pos = dir_name.find('-');
        if (pos != std::string::npos) {
            return dir_name.substr(pos + 1);
        }
    }
    return dir_name;
}

bool is_internal_connector(const std::string& short_name) {
    for (const char* prefix : kInternalPrefixes) {
        if (short_name.rfind(prefix, 0) == 0) {
            return true;
        }
    }
    return false;
}

std::string read_text_file(const std::filesystem::path& path) {
    std::ifstream file(path);
    if (!file) {
        return {};
    }
    std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    return trim(std::move(content));
}

std::vector<std::uint8_t> read_binary_file(const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return {};
    }
    return std::vector<std::uint8_t>(
        (std::istreambuf_iterator<char>(file)),
        std::istreambuf_iterator<char>());
}

std::vector<std::string> read_modes(const std::filesystem::path& path) {
    std::ifstream file(path);
    if (!file) {
        return {};
    }
    std::vector<std::string> modes;
    std::unordered_set<std::string> seen;
    std::string line;
    while (std::getline(file, line)) {
        line = trim(std::move(line));
        if (!line.empty() && seen.insert(line).second) {
            modes.push_back(std::move(line));
        }
    }
    return modes;
}

std::string decode_pnp_id(std::uint8_t b0, std::uint8_t b1) {
    const std::uint16_t raw = static_cast<std::uint16_t>((b0 << 8) | b1);
    const auto to_char = [](std::uint16_t v) -> char {
        return (v >= 1 && v <= 26) ? static_cast<char>('A' + v - 1) : '?';
    };
    std::string id;
    id.push_back(to_char((raw >> 10) & 0x1F));
    id.push_back(to_char((raw >> 5) & 0x1F));
    id.push_back(to_char(raw & 0x1F));
    return id;
}

std::optional<std::string> read_edid_descriptor_text(std::span<const std::uint8_t> block) {
    std::string text;
    for (std::size_t i = 5; i < 18; ++i) {
        const std::uint8_t ch = block[i];
        if (ch == '\n' || ch == '\0') {
            break;
        }
        if (ch >= 0x20 && ch <= 0x7E) {
            text.push_back(static_cast<char>(ch));
        }
    }
    text = trim(std::move(text));
    if (text.empty()) {
        return std::nullopt;
    }
    return text;
}

}

double EdidInfo::diagonal_inches() const {
    if (width_cm == 0 || height_cm == 0) {
        return 0.0;
    }
    const double diag_cm = std::hypot(static_cast<double>(width_cm), static_cast<double>(height_cm));
    return diag_cm / 2.54;
}

std::string DisplayInfo::display_label() const {
    if (edid.name.has_value() && !edid.name->empty()) {
        return *edid.name + " (" + short_name + ")";
    }
    return short_name.empty() ? connector : short_name;
}

EdidInfo parse_edid(std::span<const std::uint8_t> edid) {
    EdidInfo info;
    info.raw_size = edid.size();
    if (edid.size() < 128) {
        return info;
    }
    if (!std::equal(kEdidMagic.begin(), kEdidMagic.end(), edid.begin())) {
        return info;
    }
    info.valid = true;
    info.manufacturer_id = decode_pnp_id(edid[8], edid[9]);
    info.product_code = static_cast<std::uint16_t>(edid[10] | (edid[11] << 8));
    info.serial_number = static_cast<std::uint32_t>(
        edid[12] |
        (static_cast<std::uint32_t>(edid[13]) << 8) |
        (static_cast<std::uint32_t>(edid[14]) << 16) |
        (static_cast<std::uint32_t>(edid[15]) << 24));
    info.manufacture_week = edid[16];
    info.is_model_year = (edid[16] == 0xFF);
    if (edid[17] != 0) {
        info.manufacture_year = 1990 + static_cast<int>(edid[17]);
    }
    info.edid_version = std::to_string(edid[18]) + "." + std::to_string(edid[19]);
    info.width_cm = edid[21];
    info.height_cm = edid[22];

    for (const std::size_t offset : {54U, 72U, 90U, 108U}) {
        const auto block = edid.subspan(offset, 18);
        if (block[0] == 0x00 && block[1] == 0x00 && block[2] == 0x00) {
            if (block[3] == 0xFC && !info.name.has_value()) {
                info.name = read_edid_descriptor_text(block);
            } else if (block[3] == 0xFF && !info.serial_string.has_value()) {
                info.serial_string = read_edid_descriptor_text(block);
            }
        }
    }
    return info;
}

std::optional<std::string> parse_edid_monitor_name(std::span<const std::uint8_t> edid) {
    return parse_edid(edid).name;
}

std::vector<DisplayInfo> discover_displays(const DiscoverOptions& options) {
    std::error_code ec;
    if (!std::filesystem::exists(options.drm_root, ec)) {
        return {};
    }

    std::vector<std::filesystem::path> entries;
    for (const auto& entry : std::filesystem::directory_iterator(options.drm_root, ec)) {
        entries.push_back(entry.path());
    }
    std::sort(entries.begin(), entries.end());

    std::vector<DisplayInfo> displays;
    for (const auto& entry : entries) {
        const auto status_file = entry / "status";
        if (!std::filesystem::is_regular_file(status_file, ec)) {
            continue;
        }

        const std::string connector = entry.filename().string();
        const std::string short_name = connector_short_name(connector);
        const bool is_internal = is_internal_connector(short_name);
        if (is_internal && !options.include_internal) {
            continue;
        }

        const std::string status = read_text_file(status_file);
        if (status != "connected" && !options.include_disconnected) {
            continue;
        }

        DisplayInfo disp;
        disp.connector = connector;
        disp.short_name = short_name;
        disp.status = status;
        disp.dpms = read_text_file(entry / "dpms");
        disp.enabled = (read_text_file(entry / "enabled") == "enabled");
        disp.is_internal = is_internal;
        disp.is_hdmi = (short_name.find("HDMI-") != std::string::npos);

        const auto ddc_link = entry / "ddc";
        std::error_code link_ec;
        if (std::filesystem::exists(ddc_link, link_ec)) {
            const auto target = std::filesystem::canonical(ddc_link, link_ec);
            if (!link_ec) {
                const std::string target_name = target.filename().string();
                if (target_name.rfind("i2c-", 0) == 0) {
                    disp.bus_path = (options.dev_root / target_name).string();
                }
            }
        }

        if (disp.bus_path.empty() && !options.include_disconnected && !options.include_internal) {
            continue;
        }

        disp.modes = read_modes(entry / "modes");

        const auto edid_file = entry / "edid";
        if (std::filesystem::is_regular_file(edid_file, ec)) {
            const auto edid_bytes = read_binary_file(edid_file);
            if (!edid_bytes.empty()) {
                disp.edid = parse_edid(edid_bytes);
            }
        }

        displays.push_back(std::move(disp));
    }

    std::sort(displays.begin(), displays.end(), [](const DisplayInfo& a, const DisplayInfo& b) {
        if (a.is_internal != b.is_internal) {
            return !a.is_internal;
        }
        if ((a.status == "connected") != (b.status == "connected")) {
            return a.status == "connected";
        }
        if (a.is_hdmi != b.is_hdmi) {
            return a.is_hdmi;
        }
        return a.connector < b.connector;
    });
    return displays;
}

std::string resolve_bus(const std::optional<std::string>& explicit_bus) {
    if (explicit_bus.has_value() && !explicit_bus->empty()) {
        return *explicit_bus;
    }
    const auto displays = discover_displays();
    for (const auto& d : displays) {
        if (!d.bus_path.empty()) {
            return d.bus_path;
        }
    }
    throw DdcciError(
        "No connected external display with a DDC I2C bus found. "
        "Pass --bus /dev/i2c-N explicitly.");
}

}
