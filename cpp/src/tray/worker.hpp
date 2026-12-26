#pragma once

#include "ddc/capabilities.hpp"
#include "ddc/discovery.hpp"
#include "ddc/protocol.hpp"

#include <QMetaType>
#include <QObject>
#include <QString>
#include <QVector>

#include <cstdint>
#include <map>
#include <optional>
#include <vector>

struct FeatureState {
    bool supported = false;
    std::uint16_t current = 0;
    std::uint16_t max_value = 100;
    std::vector<std::uint16_t> discrete_values;
};

struct MonitorState {
    QString bus_path;
    bool ok = false;
    bool permission_denied = false;
    bool bus_busy = false;
    bool caps_loaded = false;
    QString error;
    QString model;
    QString mccs_version;
    FeatureState brightness;
    FeatureState contrast;
    FeatureState gain_red;
    FeatureState gain_green;
    FeatureState gain_blue;
    FeatureState volume;
    FeatureState mute;
    FeatureState input_source;
    FeatureState color_preset;
};

struct MonitorTelemetry {
    QString bus_path;
    bool ok = false;
    bool permission_denied = false;
    bool bus_busy = false;
    QString error;
    QString mccs_version;
    QString controller_type;
    QString firmware_level;
    QString display_tech;
    QString horiz_freq;
    QString vert_freq;
    QString active_input;
    bool caps_ok = false;
    QString caps_model;
    QString caps_mccs_version;
    QStringList supported_features;
    QString caps_raw;
};

Q_DECLARE_METATYPE(ddc::DisplayInfo)
Q_DECLARE_METATYPE(QVector<ddc::DisplayInfo>)
Q_DECLARE_METATYPE(MonitorState)
Q_DECLARE_METATYPE(MonitorTelemetry)

class DdcWorker : public QObject {
    Q_OBJECT

public:
    explicit DdcWorker(QObject* parent = nullptr);

public slots:
    void refreshDisplays(bool include_internal);
    void loadMonitorState(const QString& bus_path, bool force);
    void loadMonitorTelemetry(const QString& bus_path, bool force);
    void setVcp(const QString& bus_path, int vcp_code, int value, bool force);
    void saveSettings(const QString& bus_path, bool force);

signals:
    void displaysReady(const QVector<ddc::DisplayInfo>& displays);
    void stateReady(const MonitorState& state);
    void telemetryReady(const MonitorTelemetry& telemetry);
    void commandFinished(const QString& bus_path, int vcp_code, bool ok, const QString& message);
};
