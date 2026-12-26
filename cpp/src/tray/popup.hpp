#pragma once

#include "ddc/discovery.hpp"
#include "worker.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QTimer>
#include <QVector>
#include <QWidget>

#include <cstdint>

class ControlPopup : public QWidget {
    Q_OBJECT

public:
    explicit ControlPopup(QWidget* parent = nullptr);

    void setDisplays(const QVector<ddc::DisplayInfo>& displays);
    void applyState(const MonitorState& state);
    void showCommandStatus(bool ok, const QString& message);
    void showNearCursor();
    QString currentBus() const;
    bool forceEnabled() const;

signals:
    void monitorSelected(const QString& bus_path, bool force);
    void vcpChangeRequested(const QString& bus_path, int vcp_code, int value, bool force);
    void saveRequested(const QString& bus_path, bool force);
    void refreshRequested();
    void displayInfoRequested();

protected:
    bool event(QEvent* ev) override;

private:
    struct SliderRow {
        QWidget* container = nullptr;
        QSlider* slider = nullptr;
        QLabel* value_label = nullptr;
        QTimer* wheel_timer = nullptr;
        std::uint8_t vcp_code = 0;
    };

    SliderRow makeSliderRow(const QString& label, std::uint8_t vcp_code, QWidget* parent);
    void applySliderFeature(SliderRow& row, const FeatureState& st);
    void emitSliderValue(const SliderRow& row);

    QComboBox* monitor_combo_ = nullptr;
    QCheckBox* force_check_ = nullptr;
    QLabel* rgb_hint_label_ = nullptr;
    SliderRow brightness_;
    SliderRow contrast_;
    SliderRow gain_red_;
    SliderRow gain_green_;
    SliderRow gain_blue_;
    SliderRow volume_;
    QWidget* mute_row_ = nullptr;
    QPushButton* mute_btn_ = nullptr;
    bool muted_ = false;
    QWidget* input_row_ = nullptr;
    QComboBox* input_combo_ = nullptr;
    QWidget* preset_row_ = nullptr;
    QComboBox* preset_combo_ = nullptr;
    QPushButton* save_btn_ = nullptr;
    QLabel* status_label_ = nullptr;
    bool updating_ui_ = false;
};
