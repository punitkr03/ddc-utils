#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ddc {

struct EdidInfo {
    bool valid = false;
    std::string manufacturer_id;
    std::uint16_t product_code = 0;
    std::uint32_t serial_number = 0;
    std::uint8_t manufacture_week = 0;
    int manufacture_year = 0;
    bool is_model_year = false;
    std::string edid_version;
    std::uint8_t width_cm = 0;
    std::uint8_t height_cm = 0;
    std::optional<std::string> name;
    std::optional<std::string> serial_string;
    std::size_t raw_size = 0;

    double diagonal_inches() const;
};

struct DisplayInfo {
    std::string connector;
    std::string short_name;
    std::string status;
    std::string dpms;
    bool enabled = false;
    bool is_internal = false;
    bool is_hdmi = false;
    std::string bus_path;
    std::vector<std::string> modes;
    EdidInfo edid;

    std::string display_label() const;
};

struct DiscoverOptions {
    std::filesystem::path drm_root = "/sys/class/drm";
    std::filesystem::path dev_root = "/dev";
    bool include_internal = false;
    bool include_disconnected = false;
};

EdidInfo parse_edid(std::span<const std::uint8_t> edid);
std::optional<std::string> parse_edid_monitor_name(std::span<const std::uint8_t> edid);

std::vector<DisplayInfo> discover_displays(const DiscoverOptions& options = {});
std::string resolve_bus(const std::optional<std::string>& explicit_bus);

}
