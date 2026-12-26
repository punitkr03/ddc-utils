#include "cli/args.hpp"

#include <iostream>
#include <stdexcept>

namespace cli {

void print_usage() {
    std::cout
        << "Usage: hdmi-ddc [options] <command> [args...]\n\n"
        << "Options:\n"
        << "  --bus <path>       Explicit I2C device path (e.g. /dev/i2c-2).\n"
        << "  --force            Use I2C_SLAVE_FORCE (0x0706) instead of I2C_SLAVE (0x0703).\n"
        << "  --retries <n>      Retries per DDC/CI transaction (default: 3).\n"
        << "  --all              Include internal panels (for detect/info).\n"
        << "  -h, --help         Show this help.\n\n"
        << "Commands:\n"
        << "  detect                           List connected displays and I2C buses.\n"
        << "  info                             Show EDID/DRM info and DDC/CI metadata.\n"
        << "  caps                             Read and parse DDC/CI capabilities (0xF3).\n"
        << "  status                           Read brightness, contrast, volume, and mute.\n"
        << "  brightness [get|set <v>|step <d>]\n"
        << "  contrast   [get|set <v>|step <d>]\n"
        << "  volume     [get|set <v>|step <d>]\n"
        << "  mute       [get|on|off|toggle]\n"
        << "  input      [get|set <val>]\n"
        << "  preset     [get|set <val>]\n"
        << "  save                             Save current settings to NVRAM (0x0C).\n"
        << "  vcp        <get <code> | set <code> <val>>\n";
}

int parse_int(const std::string& text) {
    std::size_t pos = 0;
    const int val = std::stoi(text, &pos, 0);
    if (pos != text.size()) {
        throw std::invalid_argument("Invalid integer: " + text);
    }
    return val;
}

std::uint8_t parse_u8(const std::string& text) {
    const int val = parse_int(text);
    if (val < 0 || val > 0xFF) {
        throw std::out_of_range("Byte value out of range (0..255): " + text);
    }
    return static_cast<std::uint8_t>(val);
}

std::uint16_t parse_u16(const std::string& text) {
    const int val = parse_int(text);
    if (val < 0 || val > 0xFFFF) {
        throw std::out_of_range("Value out of range (0..65535): " + text);
    }
    return static_cast<std::uint16_t>(val);
}

CliOptions parse_args(int argc, char** argv) {
    CliOptions opts;
    std::vector<std::string> rest;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            opts.show_help = true;
            return opts;
        }
        if (arg == "--bus") {
            if (i + 1 >= argc) {
                throw std::invalid_argument("--bus requires a path argument.");
            }
            opts.explicit_bus = argv[++i];
        } else if (arg == "--force") {
            opts.transport.force = true;
        } else if (arg == "--all") {
            opts.include_all = true;
        } else if (arg == "--retries") {
            if (i + 1 >= argc) {
                throw std::invalid_argument("--retries requires a number.");
            }
            opts.transport.retries = parse_int(argv[++i]);
            if (opts.transport.retries < 1) {
                throw std::invalid_argument("--retries must be >= 1.");
            }
        } else {
            rest.push_back(arg);
        }
    }

    if (!rest.empty()) {
        opts.command = rest[0];
        opts.args.assign(rest.begin() + 1, rest.end());
    }
    return opts;
}

}
