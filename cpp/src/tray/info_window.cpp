#include "info_window.hpp"

#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QPushButton>
#include <QScrollArea>
#include <QSplitter>
#include <QStringList>
#include <QVBoxLayout>

DisplayInfoWindow::DisplayInfoWindow(QWidget* parent) : QWidget(parent) {
    setWindowTitle(QStringLiteral("Connected Monitors & Display Info"));
    resize(780, 520);

    auto* root = new QVBoxLayout(this);

    auto* toolbar = new QHBoxLayout();
    include_internal_check_ = new QCheckBox(QStringLiteral("Show internal panels (eDP / LVDS)"), this);
    force_check_ = new QCheckBox(QStringLiteral("Use I2C_SLAVE_FORCE"), this);
    auto* refresh_btn = new QPushButton(QStringLiteral("Refresh"), this);
    toolbar->addWidget(include_internal_check_);
    toolbar->addWidget(force_check_);
    toolbar->addStretch();
    toolbar->addWidget(refresh_btn);
    root->addLayout(toolbar);

    auto* splitter = new QSplitter(Qt::Horizontal, this);

    list_ = new QListWidget(splitter);
    list_->setMinimumWidth(210);
    splitter->addWidget(list_);

    auto* scroll = new QScrollArea(splitter);
    scroll->setWidgetResizable(true);
    auto* detail_container = new QWidget(scroll);
    auto* detail_layout = new QVBoxLayout(detail_container);

    auto make_val_label = [&]() {
        auto* lbl = new QLabel(QStringLiteral("—"), detail_container);
        lbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
        lbl->setWordWrap(true);
        return lbl;
    };

    auto* conn_box = new QGroupBox(QStringLiteral("Connection & DRM"), detail_container);
    auto* conn_form = new QFormLayout(conn_box);
    conn_label_ = make_val_label();
    status_label_ = make_val_label();
    bus_label_ = make_val_label();
    modes_label_ = make_val_label();
    conn_form->addRow(QStringLiteral("Connector:"), conn_label_);
    conn_form->addRow(QStringLiteral("Status:"), status_label_);
    conn_form->addRow(QStringLiteral("DDC I2C Bus:"), bus_label_);
    conn_form->addRow(QStringLiteral("Modes:"), modes_label_);
    detail_layout->addWidget(conn_box);

    auto* edid_box = new QGroupBox(QStringLiteral("EDID Identity"), detail_container);
    auto* edid_form = new QFormLayout(edid_box);
    model_label_ = make_val_label();
    mfg_label_ = make_val_label();
    serial_label_ = make_val_label();
    date_label_ = make_val_label();
    edid_ver_label_ = make_val_label();
    size_label_ = make_val_label();
    edid_form->addRow(QStringLiteral("Model Name:"), model_label_);
    edid_form->addRow(QStringLiteral("Manufacturer:"), mfg_label_);
    edid_form->addRow(QStringLiteral("Serial:"), serial_label_);
    edid_form->addRow(QStringLiteral("Manufacture:"), date_label_);
    edid_form->addRow(QStringLiteral("EDID Version:"), edid_ver_label_);
    edid_form->addRow(QStringLiteral("Physical Size:"), size_label_);
    detail_layout->addWidget(edid_box);

    auto* ddc_box = new QGroupBox(QStringLiteral("DDC/CI Health & Telemetry"), detail_container);
    auto* ddc_form = new QFormLayout(ddc_box);
    health_label_ = make_val_label();
    mccs_label_ = make_val_label();
    controller_label_ = make_val_label();
    firmware_label_ = make_val_label();
    tech_label_ = make_val_label();
    freq_label_ = make_val_label();
    input_label_ = make_val_label();
    ddc_form->addRow(QStringLiteral("DDC/CI Status:"), health_label_);
    ddc_form->addRow(QStringLiteral("MCCS Version:"), mccs_label_);
    ddc_form->addRow(QStringLiteral("Controller:"), controller_label_);
    ddc_form->addRow(QStringLiteral("Firmware:"), firmware_label_);
    ddc_form->addRow(QStringLiteral("Display Tech:"), tech_label_);
    ddc_form->addRow(QStringLiteral("H / V Freq:"), freq_label_);
    ddc_form->addRow(QStringLiteral("Active Input:"), input_label_);
    detail_layout->addWidget(ddc_box);

    auto* caps_box = new QGroupBox(QStringLiteral("Supported VCP Features (0xF3)"), detail_container);
    auto* caps_layout = new QVBoxLayout(caps_box);
    features_text_ = new QPlainTextEdit(caps_box);
    features_text_->setReadOnly(true);
    features_text_->setMinimumHeight(140);
    caps_layout->addWidget(features_text_);
    detail_layout->addWidget(caps_box);

    scroll->setWidget(detail_container);
    splitter->addWidget(scroll);
    splitter->setStretchFactor(1, 1);
    root->addWidget(splitter, 1);

    connect(list_, &QListWidget::currentRowChanged, this, &DisplayInfoWindow::showSelectedDisplay);
    connect(refresh_btn, &QPushButton::clicked, this, [this]() {
        emit refreshRequested(includeInternal());
    });
    connect(include_internal_check_, &QCheckBox::toggled, this, [this](bool checked) {
        emit refreshRequested(checked);
    });
    connect(force_check_, &QCheckBox::toggled, this, [this](bool) {
        showSelectedDisplay(list_->currentRow());
    });
}

bool DisplayInfoWindow::includeInternal() const {
    return include_internal_check_->isChecked();
}

void DisplayInfoWindow::setDisplays(const QVector<ddc::DisplayInfo>& displays) {
    displays_ = displays;
    const QString prev_bus = active_bus_;
    list_->blockSignals(true);
    list_->clear();
    int select_row = displays_.isEmpty() ? -1 : 0;
    for (int i = 0; i < displays_.size(); ++i) {
        const auto& d = displays_[i];
        QString title = QString::fromStdString(d.display_label());
        if (d.is_internal) {
            title += QStringLiteral(" [internal]");
        }
        list_->addItem(title);
        if (!prev_bus.isEmpty() && QString::fromStdString(d.bus_path) == prev_bus) {
            select_row = i;
        }
    }
    list_->blockSignals(false);
    if (select_row >= 0) {
        list_->setCurrentRow(select_row);
        showSelectedDisplay(select_row);
    } else {
        active_bus_.clear();
        conn_label_->setText(QStringLiteral("No connected displays found"));
        clearTelemetryLabels(QStringLiteral("—"));
    }
}

void DisplayInfoWindow::clearTelemetryLabels(const QString& status_text) {
    health_label_->setText(status_text);
    mccs_label_->setText(QStringLiteral("—"));
    controller_label_->setText(QStringLiteral("—"));
    firmware_label_->setText(QStringLiteral("—"));
    tech_label_->setText(QStringLiteral("—"));
    freq_label_->setText(QStringLiteral("—"));
    input_label_->setText(QStringLiteral("—"));
    features_text_->clear();
}

void DisplayInfoWindow::showSelectedDisplay(int row) {
    if (row < 0 || row >= displays_.size()) {
        return;
    }
    const auto& d = displays_[row];
    active_bus_ = QString::fromStdString(d.bus_path);

    conn_label_->setText(QString::fromStdString(d.connector));
    status_label_->setText(QStringLiteral("%1 (enabled: %2%3)")
                               .arg(QString::fromStdString(d.status))
                               .arg(d.enabled ? QStringLiteral("yes") : QStringLiteral("no"))
                               .arg(d.dpms.empty() ? QString() : QStringLiteral(", DPMS: %1").arg(QString::fromStdString(d.dpms))));
    bus_label_->setText(d.bus_path.empty() ? QStringLiteral("None") : QString::fromStdString(d.bus_path));

    QStringList mode_list;
    for (std::size_t i = 0; i < d.modes.size() && i < 8; ++i) {
        mode_list.push_back(QString::fromStdString(d.modes[i]));
    }
    if (d.modes.size() > 8) {
        mode_list.push_back(QStringLiteral("(+%1 more)").arg(d.modes.size() - 8));
    }
    modes_label_->setText(mode_list.isEmpty() ? QStringLiteral("—") : mode_list.join(QStringLiteral(", ")));

    if (d.edid.valid) {
        model_label_->setText(d.edid.name.has_value() ? QString::fromStdString(*d.edid.name) : QStringLiteral("—"));
        mfg_label_->setText(QStringLiteral("%1 (Product 0x%2)")
                                .arg(QString::fromStdString(d.edid.manufacturer_id),
                                     QStringLiteral("%1").arg(d.edid.product_code, 4, 16, QLatin1Char('0')).toUpper()));
        if (d.edid.serial_string.has_value()) {
            serial_label_->setText(QString::fromStdString(*d.edid.serial_string));
        } else if (d.edid.serial_number != 0) {
            serial_label_->setText(QString::number(d.edid.serial_number));
        } else {
            serial_label_->setText(QStringLiteral("—"));
        }
        date_label_->setText(d.edid.manufacture_year > 0
                                 ? (d.edid.is_model_year
                                        ? QStringLiteral("Model year %1").arg(d.edid.manufacture_year)
                                        : QStringLiteral("Week %1, %2").arg(d.edid.manufacture_week).arg(d.edid.manufacture_year))
                                 : QStringLiteral("—"));
        edid_ver_label_->setText(QStringLiteral("v%1 (%2 bytes)").arg(QString::fromStdString(d.edid.edid_version)).arg(d.edid.raw_size));
        size_label_->setText((d.edid.width_cm > 0 && d.edid.height_cm > 0)
                                 ? QStringLiteral("%1 x %2 cm (~%3\")")
                                       .arg(d.edid.width_cm)
                                       .arg(d.edid.height_cm)
                                       .arg(d.edid.diagonal_inches(), 0, 'f', 1)
                                 : QStringLiteral("—"));
    } else {
        model_label_->setText(QStringLiteral("—"));
        mfg_label_->setText(QStringLiteral("—"));
        serial_label_->setText(QStringLiteral("—"));
        date_label_->setText(QStringLiteral("—"));
        edid_ver_label_->setText(QStringLiteral("Not available"));
        size_label_->setText(QStringLiteral("—"));
    }

    if (d.is_internal) {
        clearTelemetryLabels(QStringLiteral("Internal panel (controlled via GPU backlight, not DDC/CI)."));
        return;
    }
    if (d.bus_path.empty()) {
        clearTelemetryLabels(QStringLiteral("No /dev/i2c-* bus linked to this connector."));
        return;
    }
    clearTelemetryLabels(QStringLiteral("Querying DDC/CI telemetry…"));
    emit telemetryRequested(active_bus_, force_check_->isChecked());
}

void DisplayInfoWindow::applyTelemetry(const MonitorTelemetry& t) {
    if (t.bus_path != active_bus_) {
        return;
    }
    if (t.permission_denied) {
        health_label_->setText(QStringLiteral("Permission denied: ") + t.error);
    } else if (t.bus_busy) {
        health_label_->setText(QStringLiteral("Bus busy (try I2C_SLAVE_FORCE): ") + t.error);
    } else if (!t.ok) {
        health_label_->setText(t.error.isEmpty() ? QStringLiteral("Unavailable") : t.error);
    } else {
        health_label_->setText(QStringLiteral("OK"));
    }

    const QString mccs = !t.mccs_version.isEmpty() ? t.mccs_version : t.caps_mccs_version;
    mccs_label_->setText(mccs.isEmpty() ? QStringLiteral("—") : mccs);
    controller_label_->setText(t.controller_type.isEmpty() ? QStringLiteral("—") : t.controller_type);
    firmware_label_->setText(t.firmware_level.isEmpty() ? QStringLiteral("—") : t.firmware_level);
    tech_label_->setText(t.display_tech.isEmpty() ? QStringLiteral("—") : t.display_tech);
    if (!t.horiz_freq.isEmpty() || !t.vert_freq.isEmpty()) {
        freq_label_->setText(QStringLiteral("H: %1  |  V: %2")
                                 .arg(t.horiz_freq.isEmpty() ? QStringLiteral("—") : t.horiz_freq,
                                      t.vert_freq.isEmpty() ? QStringLiteral("—") : t.vert_freq));
    } else {
        freq_label_->setText(QStringLiteral("—"));
    }
    input_label_->setText(t.active_input.isEmpty() ? QStringLiteral("—") : t.active_input);

    if (t.caps_ok && !t.supported_features.isEmpty()) {
        features_text_->setPlainText(t.supported_features.join(QLatin1Char('\n')));
    } else {
        features_text_->setPlainText(QStringLiteral("Capabilities string (0xF3) unavailable on this monitor."));
    }
}
