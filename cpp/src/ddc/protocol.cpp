#include "ddc/protocol.hpp"

#include <iomanip>
#include <sstream>

namespace ddc {

std::uint8_t calc_write_checksum(std::span<const std::uint8_t> payload) {
    std::uint8_t acc = kDdcWriteAddr;
    for (std::uint8_t b : payload) {
        acc ^= b;
    }
    return acc;
}

bool verify_reply_checksum(std::span<const std::uint8_t> reply) {
    if (reply.empty()) {
        return false;
    }
    std::uint8_t acc = kDdcReplyXorSeed;
    for (std::uint8_t b : reply) {
        acc ^= b;
    }
    return acc == 0;
}

std::vector<std::uint8_t> build_get_vcp_packet(std::uint8_t vcp_code) {
    std::vector<std::uint8_t> packet = {
        kDdcHostAddr,
        0x82,
        kOpcodeGetVcp,
        vcp_code,
    };
    packet.push_back(calc_write_checksum(packet));
    return packet;
}

std::vector<std::uint8_t> build_set_vcp_packet(std::uint8_t vcp_code, std::uint16_t value) {
    std::vector<std::uint8_t> packet = {
        kDdcHostAddr,
        0x84,
        kOpcodeSetVcp,
        vcp_code,
        static_cast<std::uint8_t>((value >> 8) & 0xFF),
        static_cast<std::uint8_t>(value & 0xFF),
    };
    packet.push_back(calc_write_checksum(packet));
    return packet;
}

std::vector<std::uint8_t> build_save_settings_packet() {
    std::vector<std::uint8_t> packet = {
        kDdcHostAddr,
        0x81,
        kOpcodeSaveSettings,
    };
    packet.push_back(calc_write_checksum(packet));
    return packet;
}

std::vector<std::uint8_t> build_caps_request_packet(std::uint16_t offset) {
    std::vector<std::uint8_t> packet = {
        kDdcHostAddr,
        0x83,
        kOpcodeCapsRequest,
        static_cast<std::uint8_t>((offset >> 8) & 0xFF),
        static_cast<std::uint8_t>(offset & 0xFF),
    };
    packet.push_back(calc_write_checksum(packet));
    return packet;
}

VcpValue parse_vcp_reply(std::span<const std::uint8_t> reply, std::uint8_t expected_vcp) {
    if (reply.size() != kVcpReplyLength) {
        throw DdcciError("Unexpected reply length " + std::to_string(reply.size()) +
                         ": " + hex_bytes(reply));
    }
    if (!verify_reply_checksum(reply)) {
        throw DdcciError("Invalid DDC/CI reply checksum: " + hex_bytes(reply));
    }
    if (reply[1] != 0x88 || reply[2] != kOpcodeVcpReply) {
        throw DdcciError("Unexpected DDC/CI reply header: " + hex_bytes(reply));
    }
    if (reply[3] == 0x01) {
        throw UnsupportedVcpError("Monitor does not support VCP " + hex_byte(expected_vcp));
    }
    if (reply[3] != 0x00) {
        throw DdcciError("DDC/CI error code " + hex_byte(reply[3]) +
                         " for VCP " + hex_byte(expected_vcp));
    }
    if (reply[4] != expected_vcp) {
        throw DdcciError("Mismatched VCP reply: expected " + hex_byte(expected_vcp) +
                         ", got " + hex_byte(reply[4]));
    }
    VcpValue out;
    out.type = reply[5];
    out.max_value = static_cast<std::uint16_t>((reply[6] << 8) | reply[7]);
    out.current = static_cast<std::uint16_t>((reply[8] << 8) | reply[9]);
    return out;
}

CapsChunk parse_caps_reply(std::span<const std::uint8_t> reply, std::uint16_t expected_offset) {
    if (reply.size() < 6) {
        throw DdcciError("Capabilities reply too short: " + std::to_string(reply.size()));
    }
    if (reply[0] != kDdcWriteAddr || (reply[1] & 0x80) == 0) {
        throw DdcciError("Unexpected capabilities reply header: " + hex_bytes(reply.first(6)));
    }
    const std::size_t body_len = static_cast<std::size_t>(reply[1] & 0x7F);
    const std::size_t total_len = body_len + 3;  // addr + len + body + checksum
    if (body_len < 3 || total_len > reply.size()) {
        throw DdcciError("Invalid capabilities reply length: body_len=" + std::to_string(body_len) +
                         " available=" + std::to_string(reply.size()));
    }
    const auto frame = reply.first(total_len);
    if (!verify_reply_checksum(frame)) {
        throw DdcciError("Invalid capabilities reply checksum: " + hex_bytes(frame));
    }
    if (frame[2] != kOpcodeCapsReply) {
        throw DdcciError("Unexpected capabilities opcode: " + hex_byte(frame[2]));
    }
    const std::uint16_t reply_offset = static_cast<std::uint16_t>((frame[3] << 8) | frame[4]);
    if (reply_offset != expected_offset) {
        throw DdcciError("Capabilities offset mismatch: expected " + std::to_string(expected_offset) +
                         ", got " + std::to_string(reply_offset));
    }
    const std::size_t data_len = body_len - 3;
    std::string text;
    text.reserve(data_len);
    for (std::size_t i = 0; i < data_len; ++i) {
        const char ch = static_cast<char>(frame[5 + i]);
        if (ch == '\0') {
            break;
        }
        text.push_back(ch);
    }
    return CapsChunk{reply_offset, std::move(text), total_len};
}

std::string hex_byte(std::uint8_t value) {
    std::ostringstream oss;
    oss << "0x" << std::uppercase << std::hex << std::setw(2) << std::setfill('0')
        << static_cast<unsigned>(value);
    return oss.str();
}

std::string hex_bytes(std::span<const std::uint8_t> bytes) {
    std::ostringstream oss;
    oss << std::uppercase << std::hex << std::setfill('0');
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        if (i > 0) {
            oss << ' ';
        }
        oss << std::setw(2) << static_cast<unsigned>(bytes[i]);
    }
    return oss.str();
}

}
