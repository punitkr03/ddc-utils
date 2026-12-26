#include "ddc/transport.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <sys/ioctl.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace ddc {
namespace {

class ScopedFd {
public:
    explicit ScopedFd(int fd) : fd_(fd) {}
    ~ScopedFd() {
        if (fd_ >= 0) {
            ::close(fd_);
        }
    }
    ScopedFd(const ScopedFd&) = delete;
    ScopedFd& operator=(const ScopedFd&) = delete;
    ScopedFd(ScopedFd&& other) noexcept : fd_(other.fd_) { other.fd_ = -1; }
    ScopedFd& operator=(ScopedFd&& other) noexcept {
        if (this != &other) {
            if (fd_ >= 0) {
                ::close(fd_);
            }
            fd_ = other.fd_;
            other.fd_ = -1;
        }
        return *this;
    }
    int get() const { return fd_; }

private:
    int fd_;
};

std::string errno_message(int err) {
    return std::strerror(err);
}

ScopedFd open_i2c(const std::string& bus_path, bool force) {
    const int fd = ::open(bus_path.c_str(), O_RDWR);
    if (fd < 0) {
        const int err = errno;
        if (err == EACCES || err == EPERM) {
            throw PermissionDeniedError(
                "Permission denied opening " + bus_path + " (" + errno_message(err) +
                "). Add your user to the 'i2c' group or install the udev rule.");
        }
        throw DdcciError("Failed to open " + bus_path + ": " + errno_message(err));
    }
    ScopedFd scoped(fd);
    const unsigned long req = force ? I2C_SLAVE_FORCE : I2C_SLAVE;
    if (::ioctl(scoped.get(), req, static_cast<unsigned long>(kDdcAddr7Bit)) < 0) {
        const int err = errno;
        if (err == EBUSY) {
            throw BusBusyError(
                "I2C address 0x37 is busy on " + bus_path + " (" + errno_message(err) +
                "). Retry with --force (I2C_SLAVE_FORCE 0x0706).");
        }
        throw DdcciError("ioctl failed on " + bus_path + ": " + errno_message(err));
    }
    return scoped;
}

void write_all(int fd, std::span<const std::uint8_t> packet) {
    const ssize_t written = ::write(fd, packet.data(), packet.size());
    if (written < 0) {
        throw DdcciError("I2C write failed: " + errno_message(errno));
    }
    if (static_cast<std::size_t>(written) != packet.size()) {
        throw DdcciError("Short I2C write: " + std::to_string(written) + "/" + std::to_string(packet.size()));
    }
}

int validate_retries(int retries) {
    return retries < 1 ? 1 : retries;
}

}

std::uint16_t clamp_value(int value, int low, int high) {
    if (low > high) {
        std::swap(low, high);
    }
    const int clamped = std::clamp(value, low, high);
    return static_cast<std::uint16_t>(std::clamp(clamped, 0, 0xFFFF));
}

void set_vcp(const std::string& bus_path, std::uint8_t vcp_code, std::uint16_t value, const TransportOptions& opts) {
    const auto packet = build_set_vcp_packet(vcp_code, value);
    const int retries = validate_retries(opts.retries);
    std::string last_err;

    for (int attempt = 0; attempt < retries; ++attempt) {
        try {
            ScopedFd fd = open_i2c(bus_path, opts.force);
            write_all(fd.get(), packet);
            std::this_thread::sleep_for(opts.write_delay);
            return;
        } catch (const PermissionDeniedError&) {
            throw;
        } catch (const BusBusyError&) {
            throw;
        } catch (const DdcciError& exc) {
            last_err = exc.what();
            if (attempt + 1 < retries) {
                std::this_thread::sleep_for(opts.write_delay);
            }
        }
    }
    throw DdcciError("Failed to write VCP " + hex_byte(vcp_code) + " on " + bus_path + ": " + last_err);
}

VcpValue get_vcp(const std::string& bus_path, std::uint8_t vcp_code, const TransportOptions& opts) {
    const auto packet = build_get_vcp_packet(vcp_code);
    const int retries = validate_retries(opts.retries);
    std::string last_err;

    for (int attempt = 0; attempt < retries; ++attempt) {
        std::array<std::uint8_t, kVcpReplyLength> reply{};
        try {
            ScopedFd fd = open_i2c(bus_path, opts.force);
            write_all(fd.get(), packet);
            std::this_thread::sleep_for(opts.read_delay);
            const ssize_t nread = ::read(fd.get(), reply.data(), reply.size());
            if (nread < 0) {
                throw DdcciError("I2C read failed: " + errno_message(errno));
            }
            return parse_vcp_reply(std::span<const std::uint8_t>(reply.data(), static_cast<std::size_t>(nread)), vcp_code);
        } catch (const PermissionDeniedError&) {
            throw;
        } catch (const BusBusyError&) {
            throw;
        } catch (const UnsupportedVcpError&) {
            throw;
        } catch (const DdcciError& exc) {
            last_err = exc.what();
            if (attempt + 1 < retries) {
                std::this_thread::sleep_for(opts.read_delay);
            }
        }
    }
    throw DdcciError("Failed to read VCP " + hex_byte(vcp_code) + " on " + bus_path + ": " + last_err);
}

VcpValue step_vcp(const std::string& bus_path, std::uint8_t vcp_code, int delta, const TransportOptions& opts) {
    VcpValue cur = get_vcp(bus_path, vcp_code, opts);
    const std::uint16_t target = clamp_value(static_cast<int>(cur.current) + delta, 0, static_cast<int>(cur.max_value));
    set_vcp(bus_path, vcp_code, target, opts);
    cur.current = target;
    return cur;
}

void save_settings(const std::string& bus_path, const TransportOptions& opts) {
    const auto packet = build_save_settings_packet();
    const int retries = validate_retries(opts.retries);
    std::string last_err;

    for (int attempt = 0; attempt < retries; ++attempt) {
        try {
            ScopedFd fd = open_i2c(bus_path, opts.force);
            write_all(fd.get(), packet);
            std::this_thread::sleep_for(opts.save_delay);
            return;
        } catch (const PermissionDeniedError&) {
            throw;
        } catch (const BusBusyError&) {
            throw;
        } catch (const DdcciError& exc) {
            last_err = exc.what();
            if (attempt + 1 < retries) {
                std::this_thread::sleep_for(opts.write_delay);
            }
        }
    }
    throw DdcciError("Failed to save settings (0x0C) on " + bus_path + ": " + last_err);
}

std::string read_capabilities_raw(const std::string& bus_path, const TransportOptions& opts) {
    constexpr int kMaxChunks = 64;
    constexpr std::uint16_t kMaxOffset = 4096;
    const int retries = validate_retries(opts.retries);

    std::string assembled;
    std::uint16_t offset = 0;

    for (int chunk_idx = 0; chunk_idx < kMaxChunks && offset < kMaxOffset; ++chunk_idx) {
        const auto packet = build_caps_request_packet(offset);
        std::string last_err;
        bool got_chunk = false;
        CapsChunk chunk;

        for (int attempt = 0; attempt < retries; ++attempt) {
            std::array<std::uint8_t, 64> reply{};
            try {
                ScopedFd fd = open_i2c(bus_path, opts.force);
                write_all(fd.get(), packet);
                std::this_thread::sleep_for(opts.read_delay);
                const ssize_t nread = ::read(fd.get(), reply.data(), reply.size());
                if (nread < 0) {
                    throw DdcciError("I2C read failed: " + errno_message(errno));
                }
                chunk = parse_caps_reply(
                    std::span<const std::uint8_t>(reply.data(), static_cast<std::size_t>(nread)),
                    offset);
                got_chunk = true;
                break;
            } catch (const PermissionDeniedError&) {
                throw;
            } catch (const BusBusyError&) {
                throw;
            } catch (const DdcciError& exc) {
                last_err = exc.what();
                if (attempt + 1 < retries) {
                    std::this_thread::sleep_for(opts.read_delay);
                }
            }
        }

        if (!got_chunk) {
            throw DdcciError("Failed to read capabilities (0xF3) at offset " +
                             std::to_string(offset) + ": " + last_err);
        }
        if (chunk.data.empty()) {
            break;
        }
        offset = static_cast<std::uint16_t>(offset + chunk.data.size());
        assembled += chunk.data;
    }

    return assembled;
}

}
