#include "worker.hpp"

#include "ddc/transport.hpp"

#include <QStringList>

namespace {

FeatureState read_feature(const std::string& bus,
                          std::uint8_t code,
                          const ddc::TransportOptions& opts,
                          const std::optional<ddc::Capabilities>& caps,
                          bool& permission_denied,
                          bool& bus_busy,
                          QString& first_err) {
    FeatureState st;
    if (caps.has_value()) {
        auto it = caps->vcp_features.find(code);
        if (it == caps->vcp_features.end()) {
            return st;
        }
        st.discrete_values = it->second;
    }
    try {
        const auto val = ddc::get_vcp(bus, code, opts);
        st.supported = true;
        st.current = val.current;
        st.max_value = val.max_value > 0 ? val.max_value : 100;
    } catch (const ddc::PermissionDeniedError& exc) {
        permission_denied = true;
        if (first_err.isEmpty()) {
            first_err = QString::fromStdString(exc.what());
        }
    } catch (const ddc::BusBusyError& exc) {
        bus_busy = true;
        if (first_err.isEmpty()) {
            first_err = QString::fromStdString(exc.what());
        }
    } catch (const ddc::UnsupportedVcpError&) {
        st.supported = false;
    } catch (const ddc::DdcciError& exc) {
        if (first_err.isEmpty()) {
            first_err = QString::fromStdString(exc.what());
        }
    }
    return st;
}

}

DdcWorker::DdcWorker(QObject* parent) : QObject(parent) {}

void DdcWorker::refreshDisplays(bool include_internal) {
    ddc::DiscoverOptions opts;
    opts.include_internal = include_internal;
    opts.include_disconnected = false;
    const auto list = ddc::discover_displays(opts);
    QVector<ddc::DisplayInfo> out;
    out.reserve(static_cast<int>(list.size()));
    for (const auto& d : list) {
        out.push_back(d);
    }
    emit displaysReady(out);
}

void DdcWorker::loadMonitorState(const QString& bus_path, bool force) {
    MonitorState state;
    state.bus_path = bus_path;
    if (bus_path.isEmpty()) {
        state.error = QStringLiteral("No DDC I2C bus associated with this display.");
        emit stateReady(state);
        return;
    }

    const std::string bus = bus_path.toStdString();
    ddc::TransportOptions opts;
    opts.force = force;
    opts.retries = 2;

    std::optional<ddc::Capabilities> caps;
    try {
        const std::string raw = ddc::read_capabilities_raw(bus, opts);
        if (!raw.empty()) {
            auto parsed = ddc::parse_capabilities(raw);
            if (!parsed.vcp_features.empty()) {
                state.caps_loaded = true;
                state.model = QString::fromStdString(parsed.model);
                state.mccs_version = QString::fromStdString(parsed.mccs_version);
                caps = std::move(parsed);
            }
        }
    } catch (const ddc::PermissionDeniedError& exc) {
        state.permission_denied = true;
        state.error = QString::fromStdString(exc.what());
        emit stateReady(state);
        return;
    } catch (const ddc::BusBusyError& exc) {
        state.bus_busy = true;
        state.error = QString::fromStdString(exc.what());
        emit stateReady(state);
        return;
    } catch (const ddc::DdcciError&) {
        // Fallback to direct 0x01 probing below.
    }

    QString first_err;
    state.brightness = read_feature(bus, ddc::kVcpBrightness, opts, caps, state.permission_denied, state.bus_busy, first_err);
    state.contrast = read_feature(bus, ddc::kVcpContrast, opts, caps, state.permission_denied, state.bus_busy, first_err);
    state.gain_red = read_feature(bus, ddc::kVcpGainRed, opts, caps, state.permission_denied, state.bus_busy, first_err);
    state.gain_green = read_feature(bus, ddc::kVcpGainGreen, opts, caps, state.permission_denied, state.bus_busy, first_err);
    state.gain_blue = read_feature(bus, ddc::kVcpGainBlue, opts, caps, state.permission_denied, state.bus_busy, first_err);
    state.volume = read_feature(bus, ddc::kVcpVolume, opts, caps, state.permission_denied, state.bus_busy, first_err);
    state.mute = read_feature(bus, ddc::kVcpMute, opts, caps, state.permission_denied, state.bus_busy, first_err);
    state.input_source = read_feature(bus, ddc::kVcpInputSource, opts, caps, state.permission_denied, state.bus_busy, first_err);
    state.color_preset = read_feature(bus, ddc::kVcpColorPreset, opts, caps, state.permission_denied, state.bus_busy, first_err);

    state.ok = state.brightness.supported || state.contrast.supported ||
               state.gain_red.supported || state.gain_green.supported || state.gain_blue.supported ||
               state.volume.supported || state.mute.supported ||
               state.input_source.supported || state.color_preset.supported;
    if (!state.ok) {
        state.error = first_err.isEmpty()
            ? QStringLiteral("Monitor did not respond to DDC/CI. Ensure DDC/CI is enabled in the OSD.")
            : first_err;
    }
    emit stateReady(state);
}

void DdcWorker::loadMonitorTelemetry(const QString& bus_path, bool force) {
    MonitorTelemetry t;
    t.bus_path = bus_path;
    if (bus_path.isEmpty()) {
        t.error = QStringLiteral("No DDC I2C bus available for this display.");
        emit telemetryReady(t);
        return;
    }

    const std::string bus = bus_path.toStdString();
    ddc::TransportOptions opts;
    opts.force = force;
    opts.retries = 2;

    try {
        const auto ver = ddc::get_vcp(bus, ddc::kVcpVersion, opts);
        t.mccs_version = QStringLiteral("%1.%2")
                             .arg((ver.current >> 8) & 0xFF)
                             .arg(ver.current & 0xFF);
        t.ok = true;
    } catch (const ddc::PermissionDeniedError& exc) {
        t.permission_denied = true;
        t.error = QString::fromStdString(exc.what());
        emit telemetryReady(t);
        return;
    } catch (const ddc::BusBusyError& exc) {
        t.bus_busy = true;
        t.error = QString::fromStdString(exc.what());
        emit telemetryReady(t);
        return;
    } catch (const ddc::DdcciError& exc) {
        t.error = QString::fromStdString(exc.what());
    }

    auto try_hex = [&](std::uint8_t code) -> QString {
        try {
            const auto v = ddc::get_vcp(bus, code, opts);
            t.ok = true;
            return QStringLiteral("0x%1 (%2)")
                .arg(v.current, 0, 16)
                .arg(v.current);
        } catch (const ddc::DdcciError&) {
            return {};
        }
    };

    t.controller_type = try_hex(ddc::kVcpControllerType);
    t.firmware_level = try_hex(ddc::kVcpFirmwareLevel);
    t.display_tech = try_hex(ddc::kVcpDisplayTech);
    t.horiz_freq = try_hex(ddc::kVcpHorizFreq);
    t.vert_freq = try_hex(ddc::kVcpVertFreq);

    try {
        const auto in = ddc::get_vcp(bus, ddc::kVcpInputSource, opts);
        t.ok = true;
        t.active_input = QStringLiteral("%1 (%2)")
                             .arg(QString::fromUtf8(ddc::input_source_name(in.current)))
                             .arg(QString::fromStdString(ddc::hex_byte(static_cast<std::uint8_t>(in.current))));
    } catch (const ddc::DdcciError&) {
    }

    try {
        const std::string raw = ddc::read_capabilities_raw(bus, opts);
        if (!raw.empty()) {
            const auto caps = ddc::parse_capabilities(raw);
            t.caps_ok = true;
            t.caps_raw = QString::fromStdString(caps.raw);
            t.caps_model = QString::fromStdString(caps.model);
            t.caps_mccs_version = QString::fromStdString(caps.mccs_version);
            for (const auto& [code, vals] : caps.vcp_features) {
                QString entry = QStringLiteral("%1 — %2")
                                    .arg(QString::fromStdString(ddc::hex_byte(code)))
                                    .arg(QString::fromUtf8(ddc::vcp_feature_name(code)));
                if (!vals.empty()) {
                    QStringList val_strs;
                    for (std::uint16_t v : vals) {
                        val_strs.push_back(QString::fromStdString(ddc::hex_byte(static_cast<std::uint8_t>(v))));
                    }
                    entry += QStringLiteral(" [%1]").arg(val_strs.join(QStringLiteral(", ")));
                }
                t.supported_features.push_back(entry);
            }
        }
    } catch (const ddc::DdcciError&) {
    }

    emit telemetryReady(t);
}

void DdcWorker::setVcp(const QString& bus_path, int vcp_code, int value, bool force) {
    ddc::TransportOptions opts;
    opts.force = force;
    opts.retries = 3;
    try {
        ddc::set_vcp(bus_path.toStdString(),
                     static_cast<std::uint8_t>(vcp_code),
                     ddc::clamp_value(value, 0, 0xFFFF),
                     opts);
        emit commandFinished(bus_path, vcp_code, true,
                             QStringLiteral("Updated %1 to %2")
                                 .arg(QString::fromStdString(ddc::hex_byte(static_cast<std::uint8_t>(vcp_code))))
                                 .arg(value));
    } catch (const std::exception& exc) {
        emit commandFinished(bus_path, vcp_code, false, QString::fromUtf8(exc.what()));
    }
}

void DdcWorker::saveSettings(const QString& bus_path, bool force) {
    ddc::TransportOptions opts;
    opts.force = force;
    opts.retries = 3;
    try {
        ddc::save_settings(bus_path.toStdString(), opts);
        emit commandFinished(bus_path, ddc::kOpcodeSaveSettings, true,
                             QStringLiteral("Saved settings to monitor NVRAM (0x0C)."));
    } catch (const std::exception& exc) {
        emit commandFinished(bus_path, ddc::kOpcodeSaveSettings, false, QString::fromUtf8(exc.what()));
    }
}
