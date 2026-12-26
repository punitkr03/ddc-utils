#include "cli/commands.hpp"

#include "cli/args.hpp"
#include "ddc/capabilities.hpp"
#include "ddc/discovery.hpp"
#include "ddc/protocol.hpp"

#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <utility>

namespace cli {
namespace {

void print_edid_summary(const ddc::DisplayInfo& d) {
    std::cout << d.connector;
    if (d.edid.name.has_value()) {
        std::cout << " (" << *d.edid.name << ")";
    }
    std::cout << ":\n";
    std::cout << "  Status:       " << d.status << " (enabled=" << (d.enabled ? "yes" : "no")
              << (d.dpms.empty() ? "" : ", dpms=" + d.dpms) << ")\n";
    std::cout << "  Type:         " << (d.is_internal ? "internal" : (d.is_hdmi ? "HDMI" : "external")) << "\n";
    std::cout << "  I2C bus:      " << (d.bus_path.empty() ? "none" : d.bus_path) << "\n";
    if (d.edid.valid) {
        std::cout << "  Manufacturer: " << d.edid.manufacturer_id
                  << "  Product: 0x" << std::uppercase << std::hex << std::setw(4) << std::setfill('0')
                  << d.edid.product_code << std::dec << std::setfill(' ') << "\n";
        if (d.edid.serial_string.has_value()) {
            std::cout << "  Serial:       " << *d.edid.serial_string << "\n";
        } else if (d.edid.serial_number != 0) {
            std::cout << "  Serial:       " << d.edid.serial_number << "\n";
        }
        if (d.edid.manufacture_year > 0) {
            std::cout << "  Date:         "
                      << (d.edid.is_model_year ? "model year " : "week " + std::to_string(d.edid.manufacture_week) + ", ")
                      << d.edid.manufacture_year << "\n";
        }
        std::cout << "  EDID:         v" << d.edid.edid_version << " (" << d.edid.raw_size << " bytes)\n";
        if (d.edid.width_cm > 0 && d.edid.height_cm > 0) {
            std::cout << "  Size:         " << static_cast<unsigned>(d.edid.width_cm) << " x "
                      << static_cast<unsigned>(d.edid.height_cm) << " cm (~"
                      << std::fixed << std::setprecision(1) << d.edid.diagonal_inches() << "\")\n";
        }
    }
    if (!d.modes.empty()) {
        std::cout << "  Modes:        ";
        const std::size_t limit = d.modes.size() < 6 ? d.modes.size() : 6;
        for (std::size_t i = 0; i < limit; ++i) {
            if (i > 0) {
                std::cout << ", ";
            }
            std::cout << d.modes[i];
        }
        if (d.modes.size() > limit) {
            std::cout << " (+" << (d.modes.size() - limit) << " more)";
        }
        std::cout << "\n";
    }
}

}

int cmd_detect(bool include_all) {
    const auto displays = ddc::discover_displays({"/sys/class/drm", "/dev", include_all, false});
    if (displays.empty()) {
        std::cout << "No connected displays found.\n";
        return 1;
    }
    for (const auto& d : displays) {
        std::cout << d.connector;
        if (d.edid.name.has_value()) {
            std::cout << " (" << *d.edid.name << ")";
        }
        std::cout << ": " << (d.bus_path.empty() ? "no-ddc" : d.bus_path);
        if (d.is_internal) {
            std::cout << " [internal]";
        }
        std::cout << "\n";
    }
    return 0;
}

int cmd_info(bool include_all, const ddc::TransportOptions& opts, const std::optional<std::string>& explicit_bus) {
    const auto displays = ddc::discover_displays({"/sys/class/drm", "/dev", include_all, false});
    if (displays.empty()) {
        std::cout << "No connected displays found.\n";
        return 1;
    }
    for (const auto& d : displays) {
        print_edid_summary(d);
        if (!d.bus_path.empty() && !d.is_internal) {
            const std::string bus = explicit_bus.has_value() ? *explicit_bus : d.bus_path;
            try {
                const auto ver = ddc::get_vcp(bus, ddc::kVcpVersion, opts);
                std::cout << "  MCCS ver:     " << ((ver.current >> 8) & 0xFF) << "." << (ver.current & 0xFF) << "\n";
            } catch (const ddc::DdcciError& exc) {
                std::cout << "  DDC/CI:       unavailable (" << exc.what() << ")\n";
                continue;
            }
            for (const auto& [code, label] : std::vector<std::pair<std::uint8_t, const char*>>{
                     {ddc::kVcpControllerType, "Controller"},
                     {ddc::kVcpFirmwareLevel, "Firmware"},
                     {ddc::kVcpHorizFreq, "H-Freq raw"},
                     {ddc::kVcpVertFreq, "V-Freq raw"},
                 }) {
                try {
                    const auto v = ddc::get_vcp(bus, code, opts);
                    std::cout << "  " << std::left << std::setw(14) << std::setfill(' ')
                              << (std::string(label) + ":")
                              << "0x" << std::uppercase << std::hex << v.current << std::dec
                              << " (" << v.current << ")\n";
                } catch (const ddc::DdcciError&) {
                }
            }
        }
    }
    return 0;
}

int cmd_caps(const std::string& bus, const ddc::TransportOptions& opts) {
    const std::string raw = ddc::read_capabilities_raw(bus, opts);
    const auto caps = ddc::parse_capabilities(raw);
    if (!caps.model.empty()) {
        std::cout << "Model: " << caps.model << "\n";
    }
    if (!caps.mccs_version.empty()) {
        std::cout << "MCCS version: " << caps.mccs_version << "\n";
    }
    if (!caps.commands.empty()) {
        std::cout << "Commands:";
        for (std::uint8_t op : caps.commands) {
            std::cout << " " << ddc::hex_byte(op);
        }
        std::cout << "\n";
    }
    std::cout << "VCP Features:\n";
    for (const auto& [code, vals] : caps.vcp_features) {
        std::cout << "  " << ddc::hex_byte(code) << " (" << ddc::vcp_feature_name(code) << ")";
        if (!vals.empty()) {
            std::cout << " [";
            for (std::size_t i = 0; i < vals.size(); ++i) {
                if (i > 0) {
                    std::cout << ", ";
                }
                std::cout << ddc::hex_byte(static_cast<std::uint8_t>(vals[i]));
            }
            std::cout << "]";
        }
        std::cout << "\n";
    }
    return 0;
}

int cmd_status(const std::string& bus, const ddc::TransportOptions& opts) {
    const std::pair<std::uint8_t, const char*> features[] = {
        {ddc::kVcpBrightness, "Brightness"},
        {ddc::kVcpContrast, "Contrast"},
        {ddc::kVcpVolume, "Volume"},
    };
    for (const auto& [code, label] : features) {
        try {
            const auto v = ddc::get_vcp(bus, code, opts);
            std::cout << label << ": " << v.current << "/" << v.max_value << "\n";
        } catch (const ddc::DdcciError& exc) {
            std::cout << label << ": unavailable (" << exc.what() << ")\n";
        }
    }
    try {
        const auto mute = ddc::get_vcp(bus, ddc::kVcpMute, opts);
        std::cout << "Mute: " << ddc::mute_state_name(mute.current) << "\n";
    } catch (const ddc::DdcciError& exc) {
        std::cout << "Mute: unavailable (" << exc.what() << ")\n";
    }
    try {
        const auto in = ddc::get_vcp(bus, ddc::kVcpInputSource, opts);
        std::cout << "Input: " << ddc::input_source_name(in.current) << " ("
                  << ddc::hex_byte(static_cast<std::uint8_t>(in.current)) << ")\n";
    } catch (const ddc::DdcciError&) {
    }
    return 0;
}

int cmd_feature(const std::string& bus,
                std::uint8_t code,
                const char* label,
                const std::vector<std::string>& args,
                const ddc::TransportOptions& opts) {
    const std::string action = args.empty() ? "get" : args[0];
    if (action == "get") {
        const auto v = ddc::get_vcp(bus, code, opts);
        std::cout << label << ": " << v.current << "/" << v.max_value << "\n";
        return 0;
    }
    if (action == "set" && args.size() == 2) {
        const auto val = parse_u16(args[1]);
        ddc::set_vcp(bus, code, val, opts);
        std::cout << label << ": set to " << val << "\n";
        return 0;
    }
    if (action == "step" && args.size() == 2) {
        const int delta = parse_int(args[1]);
        const auto v = ddc::step_vcp(bus, code, delta, opts);
        std::cout << label << ": " << v.current << "/" << v.max_value << "\n";
        return 0;
    }
    throw std::invalid_argument(std::string("Usage: ") + label + " [get | set <val> | step <delta>]");
}

int cmd_mute(const std::string& bus, const std::vector<std::string>& args, const ddc::TransportOptions& opts) {
    const std::string state = args.empty() ? "get" : args[0];
    if (state == "get") {
        const auto cur = ddc::get_vcp(bus, ddc::kVcpMute, opts);
        std::cout << "Mute: " << ddc::mute_state_name(cur.current) << "\n";
        return 0;
    }
    std::uint16_t target = 0;
    if (state == "on") {
        target = ddc::kMuteOn;
    } else if (state == "off") {
        target = ddc::kMuteOff;
    } else if (state == "toggle") {
        const auto cur = ddc::get_vcp(bus, ddc::kVcpMute, opts);
        target = (cur.current == ddc::kMuteOn) ? ddc::kMuteOff : ddc::kMuteOn;
    } else {
        throw std::invalid_argument("Usage: mute [get|on|off|toggle]");
    }
    ddc::set_vcp(bus, ddc::kVcpMute, target, opts);
    std::cout << "Mute: " << ddc::mute_state_name(target) << "\n";
    return 0;
}

int cmd_enum_feature(const std::string& bus,
                     std::uint8_t code,
                     const char* label,
                     const char* (*namer)(std::uint16_t),
                     const std::vector<std::string>& args,
                     const ddc::TransportOptions& opts) {
    const std::string action = args.empty() ? "get" : args[0];
    if (action == "get") {
        const auto v = ddc::get_vcp(bus, code, opts);
        std::cout << label << ": " << namer(v.current) << " ("
                  << ddc::hex_byte(static_cast<std::uint8_t>(v.current)) << ")\n";
        return 0;
    }
    if (action == "set" && args.size() == 2) {
        const auto val = parse_u16(args[1]);
        ddc::set_vcp(bus, code, val, opts);
        std::cout << label << ": set to " << namer(val) << " ("
                  << ddc::hex_byte(static_cast<std::uint8_t>(val)) << ")\n";
        return 0;
    }
    throw std::invalid_argument(std::string("Usage: ") + label + " [get | set <value>]");
}

int cmd_save(const std::string& bus, const ddc::TransportOptions& opts) {
    ddc::save_settings(bus, opts);
    std::cout << "Settings saved to monitor NVRAM (0x0C).\n";
    return 0;
}

int cmd_vcp(const std::string& bus, const std::vector<std::string>& args, const ddc::TransportOptions& opts) {
    if (args.size() == 2 && args[0] == "get") {
        const auto code = parse_u8(args[1]);
        const auto v = ddc::get_vcp(bus, code, opts);
        std::cout << "VCP " << ddc::hex_byte(code) << ": " << v.current << "/" << v.max_value << "\n";
        return 0;
    }
    if (args.size() == 3 && args[0] == "set") {
        const auto code = parse_u8(args[1]);
        const auto val = parse_u16(args[2]);
        ddc::set_vcp(bus, code, val, opts);
        std::cout << "VCP " << ddc::hex_byte(code) << ": set to " << val << "\n";
        return 0;
    }
    throw std::invalid_argument("Usage: vcp <get <code> | set <code> <val>>");
}

}
