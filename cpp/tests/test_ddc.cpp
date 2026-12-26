#include "ddc/capabilities.hpp"
#include "ddc/discovery.hpp"
#include "ddc/protocol.hpp"
#include "ddc/transport.hpp"

#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <unistd.h>
#include <vector>

namespace {

int g_failures = 0;

void check(bool cond, const std::string& msg) {
    if (!cond) {
        std::cerr << "FAIL: " << msg << "\n";
        ++g_failures;
    }
}

std::vector<std::uint8_t> make_edid(const std::string& name, const std::string& serial = "SN12345") {
    std::vector<std::uint8_t> edid(128, 0);
    const std::uint8_t magic[8] = {0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00};
    std::memcpy(edid.data(), magic, 8);
    // PNP ID "DEL": D=4, E=5, L=12 -> (4<<10)|(5<<5)|12 = 0x10AC
    edid[8] = 0x10;
    edid[9] = 0xAC;
    edid[10] = 0x34;
    edid[11] = 0x12;
    edid[16] = 20;
    edid[17] = 34;
    edid[18] = 1;
    edid[19] = 4;
    edid[21] = 60;
    edid[22] = 34;

    auto write_desc = [&](std::size_t off, std::uint8_t tag, const std::string& text) {
        edid[off + 0] = 0;
        edid[off + 1] = 0;
        edid[off + 2] = 0;
        edid[off + 3] = tag;
        edid[off + 4] = 0;
        std::string padded = text.substr(0, 12) + "\n";
        while (padded.size() < 13) {
            padded.push_back(' ');
        }
        std::memcpy(edid.data() + off + 5, padded.data(), 13);
    };
    write_desc(54, 0xFC, name);
    write_desc(72, 0xFF, serial);
    return edid;
}

std::vector<std::uint8_t> finalize_reply(std::vector<std::uint8_t> body) {
    std::uint8_t chk = ddc::kDdcReplyXorSeed;
    for (std::uint8_t b : body) {
        chk ^= b;
    }
    body.push_back(chk);
    return body;
}

void test_packets() {
    const auto set_pkt = ddc::build_set_vcp_packet(ddc::kVcpBrightness, 50);
    const std::vector<std::uint8_t> exp_set = {0x51, 0x84, 0x03, 0x10, 0x00, 0x32, 0x9A};
    check(set_pkt == exp_set, "build_set_vcp_packet brightness=50");

    const auto get_pkt = ddc::build_get_vcp_packet(ddc::kVcpBrightness);
    const std::vector<std::uint8_t> exp_get = {0x51, 0x82, 0x01, 0x10, 0xAC};
    check(get_pkt == exp_get, "build_get_vcp_packet brightness");

    const auto save_pkt = ddc::build_save_settings_packet();
    const std::vector<std::uint8_t> exp_save = {0x51, 0x81, 0x0C, 0xB2};
    check(save_pkt == exp_save, "build_save_settings_packet");

    const auto caps_pkt = ddc::build_caps_request_packet(0x0000);
    const std::vector<std::uint8_t> exp_caps = {0x51, 0x83, 0xF3, 0x00, 0x00, 0x4F};
    check(caps_pkt == exp_caps, "build_caps_request_packet offset=0");

    const auto ok_reply = finalize_reply({0x6E, 0x88, 0x02, 0x00, 0x10, 0x00, 0x00, 0x64, 0x00, 0x32});
    const ddc::VcpValue v = ddc::parse_vcp_reply(ok_reply, 0x10);
    check(v.current == 50 && v.max_value == 100 && v.type == 0, "parse_vcp_reply valid");

    auto bad_reply = ok_reply;
    bad_reply.back() = 0x00;
    bool caught_bad = false;
    try {
        (void)ddc::parse_vcp_reply(bad_reply, 0x10);
    } catch (const ddc::DdcciError&) {
        caught_bad = true;
    }
    check(caught_bad, "parse_vcp_reply rejects bad checksum");

    const auto unsup_reply = finalize_reply({0x6E, 0x88, 0x02, 0x01, 0x62, 0x00, 0x00, 0x00, 0x00, 0x00});
    bool caught_unsup = false;
    try {
        (void)ddc::parse_vcp_reply(unsup_reply, 0x62);
    } catch (const ddc::UnsupportedVcpError&) {
        caught_unsup = true;
    }
    check(caught_unsup, "parse_vcp_reply throws UnsupportedVcpError");
}

void test_caps() {
    const std::string text = "(prot(monitor)model(EXAMPLE24)mccs_ver(2.1)cmds(01 02 03 0C F3)"
                             "vcp(10 12 14(05 06 08 0B) 60(01 03) 62 8D(01 02) D6(01 05) DF))";
    std::vector<std::uint8_t> body = {
        0x6E,
        static_cast<std::uint8_t>(0x80 | (3 + 10)),
        0xE3,
        0x00,
        0x00,
    };
    const std::string chunk_str = text.substr(0, 10);
    for (char c : chunk_str) {
        body.push_back(static_cast<std::uint8_t>(c));
    }
    const auto reply = finalize_reply(std::move(body));
    const auto chunk = ddc::parse_caps_reply(reply, 0);
    check(chunk.offset == 0 && chunk.data == chunk_str, "parse_caps_reply chunk");

    const auto caps = ddc::parse_capabilities(text);
    check(caps.model == "EXAMPLE24", "capabilities model");
    check(caps.mccs_version == "2.1", "capabilities mccs_version");
    check(caps.supports_command(0x0C) && caps.supports_command(0xF3), "capabilities commands");
    check(caps.supports_vcp(0x10) && caps.supports_vcp(0x62) && !caps.supports_vcp(0x99), "capabilities vcp presence");
    check(caps.vcp_features.at(0x14).size() == 4, "capabilities vcp 0x14 presets");
    check(caps.vcp_features.at(0x60) == std::vector<std::uint16_t>({0x01, 0x03}), "capabilities vcp 0x60 values");
    check(caps.vcp_features.at(0x8D) == std::vector<std::uint16_t>({0x01, 0x02}), "capabilities vcp 0x8D values");
}

void test_edid_and_discovery() {
    const auto edid_bytes = make_edid("DELL U2723QE", "ABC123");
    const auto edid = ddc::parse_edid(edid_bytes);
    check(edid.valid, "edid valid");
    check(edid.manufacturer_id == "DEL", "edid PNP ID DEL");
    check(edid.product_code == 0x1234, "edid product code");
    check(edid.manufacture_week == 20 && edid.manufacture_year == 2024, "edid date");
    check(edid.edid_version == "1.4", "edid version 1.4");
    check(edid.name.has_value() && *edid.name == "DELL U2723QE", "edid name");
    check(edid.serial_string.has_value() && *edid.serial_string == "ABC123", "edid serial");
    check(edid.diagonal_inches() > 26.5 && edid.diagonal_inches() < 27.5, "edid diagonal inches");

    const std::vector<std::uint8_t> short_edid(16, 0);
    check(!ddc::parse_edid_monitor_name(short_edid).has_value(), "short edid rejected");

    namespace fs = std::filesystem;
    const fs::path tmp = fs::temp_directory_path() / ("hdmi_ddc_test_" + std::to_string(::getpid()));
    fs::remove_all(tmp);
    const fs::path drm = tmp / "drm";
    const fs::path dev = tmp / "dev";
    fs::create_directories(drm);
    fs::create_directories(dev);

    for (int i = 1; i <= 3; ++i) {
        fs::create_directories(tmp / ("i2c-" + std::to_string(i)));
    }

    auto add_conn = [&](const std::string& name, const std::string& status, int idx, const std::vector<std::uint8_t>* bytes) {
        const fs::path c = drm / name;
        fs::create_directories(c);
        { std::ofstream f(c / "status"); f << status << "\n"; }
        { std::ofstream f(c / "enabled"); f << (status == "connected" ? "enabled\n" : "disabled\n"); }
        { std::ofstream f(c / "modes"); f << "1920x1080\n1920x1080\n1280x720\n"; }
        fs::create_directory_symlink(tmp / ("i2c-" + std::to_string(idx)), c / "ddc");
        if (bytes != nullptr) {
            std::ofstream f(c / "edid", std::ios::binary);
            f.write(reinterpret_cast<const char*>(bytes->data()), static_cast<std::streamsize>(bytes->size()));
        }
    };

    const auto lg = make_edid("LG HDR 4K");
    add_conn("card1-eDP-1", "connected", 1, nullptr);
    add_conn("card1-DP-1", "connected", 3, nullptr);
    add_conn("card1-HDMI-A-1", "connected", 2, &lg);
    add_conn("card1-HDMI-A-2", "disconnected", 2, nullptr);

    const auto ext = ddc::discover_displays({drm, dev, false, false});
    check(ext.size() == 2, "discover external count == 2");
    if (ext.size() == 2) {
        check(ext[0].connector == "card1-HDMI-A-1", "HDMI preferred first");
        check(ext[0].bus_path == (dev / "i2c-2").string(), "HDMI bus path");
        check(ext[0].edid.name.has_value() && *ext[0].edid.name == "LG HDR 4K", "HDMI name");
        check(ext[0].modes.size() == 2, "modes deduplicated");
        check(ext[1].connector == "card1-DP-1", "DP second");
    }

    const auto with_int = ddc::discover_displays({drm, dev, true, false});
    check(with_int.size() == 3, "discover with internal == 3");

    fs::remove_all(tmp);
}

void test_clamp() {
    check(ddc::clamp_value(115, 0, 100) == 100, "clamp high");
    check(ddc::clamp_value(-15, 0, 100) == 0, "clamp low");
    check(ddc::clamp_value(42, 0, 100) == 42, "clamp mid");
}

}

int main() {
    test_packets();
    test_caps();
    test_edid_and_discovery();
    test_clamp();
    if (g_failures > 0) {
        std::cerr << g_failures << " test(s) failed.\n";
        return 1;
    }
    std::cout << "All ddc_core tests passed.\n";
    return 0;
}
