#pragma once

#include "ddc/discovery.hpp"
#include "worker.hpp"

#include <QCheckBox>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QVector>
#include <QWidget>

class DisplayInfoWindow : public QWidget {
    Q_OBJECT

public:
    explicit DisplayInfoWindow(QWidget* parent = nullptr);

    void setDisplays(const QVector<ddc::DisplayInfo>& displays);
    void applyTelemetry(const MonitorTelemetry& telemetry);
    bool includeInternal() const;

signals:
    void refreshRequested(bool include_internal);
    void telemetryRequested(const QString& bus_path, bool force);

private:
    void showSelectedDisplay(int row);
    void clearTelemetryLabels(const QString& status_text);

    QVector<ddc::DisplayInfo> displays_;
    QListWidget* list_ = nullptr;
    QCheckBox* include_internal_check_ = nullptr;
    QCheckBox* force_check_ = nullptr;

    QLabel* conn_label_ = nullptr;
    QLabel* status_label_ = nullptr;
    QLabel* bus_label_ = nullptr;
    QLabel* modes_label_ = nullptr;

    QLabel* model_label_ = nullptr;
    QLabel* mfg_label_ = nullptr;
    QLabel* serial_label_ = nullptr;
    QLabel* date_label_ = nullptr;
    QLabel* edid_ver_label_ = nullptr;
    QLabel* size_label_ = nullptr;

    QLabel* health_label_ = nullptr;
    QLabel* mccs_label_ = nullptr;
    QLabel* controller_label_ = nullptr;
    QLabel* firmware_label_ = nullptr;
    QLabel* tech_label_ = nullptr;
    QLabel* freq_label_ = nullptr;
    QLabel* input_label_ = nullptr;

    QPlainTextEdit* features_text_ = nullptr;
    QString active_bus_;
};
