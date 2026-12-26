#pragma once

#include "ddc/transport.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace cli {

struct CliOptions {
    bool show_help = false;
    bool include_all = false;
    std::optional<std::string> explicit_bus;
    ddc::TransportOptions transport;
    std::string command;
    std::vector<std::string> args;
};

void print_usage();

// Throws std::invalid_argument or std::out_of_range on invalid input.
CliOptions parse_args(int argc, char** argv);

int parse_int(const std::string& text);
std::uint8_t parse_u8(const std::string& text);
std::uint16_t parse_u16(const std::string& text);

}
