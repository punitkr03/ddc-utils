#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace ddc {

// 0x50/0xA0 is EDID and 0x3A/0x74 is HDCP.
inline constexpr std::uint8_t kDdcAddr7Bit = 0x37;
inline constexpr std::uint8_t kDdcWriteAddr = static_cast<std::uint8_t>(kDdcAddr7Bit << 1);
inline constexpr std::uint8_t kDdcHostAddr = 0x51;
inline constexpr std::uint8_t kDdcReplyXorSeed = 0x50;

inline constexpr std::uint8_t kOpcodeGetVcp = 0x01;
inline constexpr std::uint8_t kOpcodeVcpReply = 0x02;
inline constexpr std::uint8_t kOpcodeSetVcp = 0x03;
inline constexpr std::uint8_t kOpcodeSaveSettings = 0x0C;
inline constexpr std::uint8_t kOpcodeCapsReply = 0xE3;
inline constexpr std::uint8_t kOpcodeCapsRequest = 0xF3;

inline constexpr std::uint8_t kVcpBrightness = 0x10;
inline constexpr std::uint8_t kVcpContrast = 0x12;
inline constexpr std::uint8_t kVcpColorPreset = 0x14;
inline constexpr std::uint8_t kVcpGainRed = 0x16;
inline constexpr std::uint8_t kVcpGainGreen = 0x18;
inline constexpr std::uint8_t kVcpGainBlue = 0x1A;
inline constexpr std::uint8_t kVcpInputSource = 0x60;
inline constexpr std::uint8_t kVcpVolume = 0x62;
inline constexpr std::uint8_t kVcpMute = 0x8D;
inline constexpr std::uint8_t kVcpHorizFreq = 0xAC;
inline constexpr std::uint8_t kVcpVertFreq = 0xAE;
inline constexpr std::uint8_t kVcpDisplayTech = 0xB6;
inline constexpr std::uint8_t kVcpControllerType = 0xC8;
inline constexpr std::uint8_t kVcpFirmwareLevel = 0xC9;
inline constexpr std::uint8_t kVcpPowerMode = 0xD6;
inline constexpr std::uint8_t kVcpVersion = 0xDF;

inline constexpr std::uint16_t kMuteOn = 0x01;
inline constexpr std::uint16_t kMuteOff = 0x02;

inline constexpr std::size_t kVcpReplyLength = 11;

class DdcciError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class UnsupportedVcpError : public DdcciError {
public:
    using DdcciError::DdcciError;
};

class PermissionDeniedError : public DdcciError {
public:
    using DdcciError::DdcciError;
};

class BusBusyError : public DdcciError {
public:
    using DdcciError::DdcciError;
};

struct VcpValue {
    std::uint16_t current = 0;
    std::uint16_t max_value = 0;
    std::uint8_t type = 0;  // 0x00 = set parameter, 0x01 = momentary
};

struct CapsChunk {
    std::uint16_t offset = 0;
    std::string data;
    std::size_t packet_length = 0;
};

std::uint8_t calc_write_checksum(std::span<const std::uint8_t> payload);
bool verify_reply_checksum(std::span<const std::uint8_t> reply);

std::vector<std::uint8_t> build_get_vcp_packet(std::uint8_t vcp_code);
std::vector<std::uint8_t> build_set_vcp_packet(std::uint8_t vcp_code, std::uint16_t value);
std::vector<std::uint8_t> build_save_settings_packet();
std::vector<std::uint8_t> build_caps_request_packet(std::uint16_t offset);

VcpValue parse_vcp_reply(std::span<const std::uint8_t> reply, std::uint8_t expected_vcp);
CapsChunk parse_caps_reply(std::span<const std::uint8_t> reply, std::uint16_t expected_offset);

std::string hex_byte(std::uint8_t value);
std::string hex_bytes(std::span<const std::uint8_t> bytes);

}
