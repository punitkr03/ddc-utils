#include "cli/args.hpp"
#include "cli/commands.hpp"
#include "ddc/capabilities.hpp"
#include "ddc/discovery.hpp"
#include "ddc/protocol.hpp"

#include <iostream>
#include <stdexcept>
#include <string>

int main(int argc, char** argv) {
    cli::CliOptions opts;
    try {
        opts = cli::parse_args(argc, argv);
    } catch (const std::exception& exc) {
        std::cerr << "Error: " << exc.what() << "\n";
        return 2;
    }

    if (opts.show_help) {
        cli::print_usage();
        return 0;
    }
    if (opts.command.empty()) {
        cli::print_usage();
        return 2;
    }

    const std::string& cmd = opts.command;
    try {
        if (cmd == "detect") {
            return cli::cmd_detect(opts.include_all);
        }
        if (cmd == "info") {
            return cli::cmd_info(opts.include_all, opts.transport, opts.explicit_bus);
        }

        const std::string bus = ddc::resolve_bus(opts.explicit_bus);
        if (cmd == "caps") {
            return cli::cmd_caps(bus, opts.transport);
        }
        if (cmd == "status") {
            return cli::cmd_status(bus, opts.transport);
        }
        if (cmd == "brightness") {
            return cli::cmd_feature(bus, ddc::kVcpBrightness, "Brightness", opts.args, opts.transport);
        }
        if (cmd == "contrast") {
            return cli::cmd_feature(bus, ddc::kVcpContrast, "Contrast", opts.args, opts.transport);
        }
        if (cmd == "volume") {
            return cli::cmd_feature(bus, ddc::kVcpVolume, "Volume", opts.args, opts.transport);
        }
        if (cmd == "mute") {
            return cli::cmd_mute(bus, opts.args, opts.transport);
        }
        if (cmd == "input") {
            return cli::cmd_enum_feature(bus, ddc::kVcpInputSource, "Input", ddc::input_source_name, opts.args, opts.transport);
        }
        if (cmd == "preset") {
            return cli::cmd_enum_feature(bus, ddc::kVcpColorPreset, "Preset", ddc::color_preset_name, opts.args, opts.transport);
        }
        if (cmd == "save") {
            return cli::cmd_save(bus, opts.transport);
        }
        if (cmd == "vcp") {
            return cli::cmd_vcp(bus, opts.args, opts.transport);
        }
        throw std::invalid_argument("Unknown command: " + cmd);
    } catch (const std::exception& exc) {
        std::cerr << "Error: " << exc.what() << "\n";
        return 1;
    }
}
