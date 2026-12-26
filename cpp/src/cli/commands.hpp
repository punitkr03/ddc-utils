#pragma once

#include "ddc/transport.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace cli {

int cmd_detect(bool include_all);
int cmd_info(bool include_all, const ddc::TransportOptions& opts, const std::optional<std::string>& explicit_bus);
int cmd_caps(const std::string& bus, const ddc::TransportOptions& opts);
int cmd_status(const std::string& bus, const ddc::TransportOptions& opts);

int cmd_feature(const std::string& bus,
                std::uint8_t code,
                const char* label,
                const std::vector<std::string>& args,
                const ddc::TransportOptions& opts);

int cmd_mute(const std::string& bus, const std::vector<std::string>& args, const ddc::TransportOptions& opts);

int cmd_enum_feature(const std::string& bus,
                     std::uint8_t code,
                     const char* label,
                     const char* (*namer)(std::uint16_t),
                     const std::vector<std::string>& args,
                     const ddc::TransportOptions& opts);

int cmd_save(const std::string& bus, const ddc::TransportOptions& opts);
int cmd_vcp(const std::string& bus, const std::vector<std::string>& args, const ddc::TransportOptions& opts);

}
