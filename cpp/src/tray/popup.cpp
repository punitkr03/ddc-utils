#include "popup.hpp"

#include "ddc/capabilities.hpp"
#include "ddc/protocol.hpp"

#include <QCursor>
#include <QEvent>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QScreen>
#include <QVBoxLayout>

#include <algorithm>

ControlPopup::ControlPopup(QWidget *parent)
    : QWidget(parent, Qt::Tool | Qt::WindowStaysOnTopHint)
{
    setWindowTitle(QStringLiteral("Display Controls"));
    setMinimumWidth(310);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(8);

    auto *top_row = new QHBoxLayout();
    monitor_combo_ = new QComboBox(this);
    monitor_combo_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    auto *refresh_btn = new QPushButton(QStringLiteral("Refresh"), this);
    top_row->addWidget(monitor_combo_);
    top_row->addWidget(refresh_btn);
    root->addLayout(top_row);

    brightness_ = makeSliderRow(QStringLiteral("Brightness"), ddc::kVcpBrightness, this);
    contrast_ = makeSliderRow(QStringLiteral("Contrast"), ddc::kVcpContrast, this);
    rgb_hint_label_ = new QLabel(QStringLiteral("Change preset to User if RGB settings do not work"), this);
    rgb_hint_label_->setWordWrap(true);
    rgb_hint_label_->setStyleSheet(QStringLiteral("color: palette(placeholder-text); font-size: 11px;"));
    gain_red_ = makeSliderRow(QStringLiteral("Red Gain"), ddc::kVcpGainRed, this);
    gain_green_ = makeSliderRow(QStringLiteral("Green Gain"), ddc::kVcpGainGreen, this);
    gain_blue_ = makeSliderRow(QStringLiteral("Blue Gain"), ddc::kVcpGainBlue, this);
    volume_ = makeSliderRow(QStringLiteral("Volume"), ddc::kVcpVolume, this);
    root->addWidget(brightness_.container);
    root->addWidget(contrast_.container);
    root->addWidget(rgb_hint_label_);
    root->addWidget(gain_red_.container);
    root->addWidget(gain_green_.container);
    root->addWidget(gain_blue_.container);
    root->addWidget(volume_.container);

    mute_row_ = new QWidget(this);
    auto *mute_layout = new QHBoxLayout(mute_row_);
    mute_layout->setContentsMargins(0, 0, 0, 0);
    mute_layout->addWidget(new QLabel(QStringLiteral("Audio Mute"), mute_row_));
    mute_layout->addStretch();
    mute_btn_ = new QPushButton(QStringLiteral("Off"), mute_row_);
    mute_btn_->setCheckable(true);
    mute_layout->addWidget(mute_btn_);
    root->addWidget(mute_row_);

    input_row_ = new QWidget(this);
    auto *input_layout = new QHBoxLayout(input_row_);
    input_layout->setContentsMargins(0, 0, 0, 0);
    input_layout->addWidget(new QLabel(QStringLiteral("Input Source"), input_row_));
    input_combo_ = new QComboBox(input_row_);
    input_layout->addWidget(input_combo_, 1);
    root->addWidget(input_row_);

    preset_row_ = new QWidget(this);
    auto *preset_layout = new QHBoxLayout(preset_row_);
    preset_layout->setContentsMargins(0, 0, 0, 0);
    preset_layout->addWidget(new QLabel(QStringLiteral("Color Preset"), preset_row_));
    preset_combo_ = new QComboBox(preset_row_);
    preset_layout->addWidget(preset_combo_, 1);
    root->addWidget(preset_row_);

    auto *action_row = new QHBoxLayout();
    save_btn_ = new QPushButton(QStringLiteral("Save (0x0C)"), this);
    auto *info_btn = new QPushButton(QStringLiteral("Display Info…"), this);
    action_row->addWidget(save_btn_);
    action_row->addStretch();
    action_row->addWidget(info_btn);
    root->addLayout(action_row);

    force_check_ = new QCheckBox(QStringLiteral("Use I2C_SLAVE_FORCE (0x0706)"), this);
    root->addWidget(force_check_);

    status_label_ = new QLabel(QStringLiteral("Loading displays…"), this);
    status_label_->setWordWrap(true);
    status_label_->setStyleSheet(QStringLiteral("color: palette(placeholder-text); font-size: 11px;"));
    root->addWidget(status_label_);

    connect(monitor_combo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int)
            {
        if (updating_ui_) {
            return;
        }
        status_label_->setText(QStringLiteral("Reading monitor state…"));
        emit monitorSelected(currentBus(), forceEnabled()); });
    connect(refresh_btn, &QPushButton::clicked, this, [this]()
            {
        status_label_->setText(QStringLiteral("Refreshing…"));
        emit refreshRequested(); });
    connect(force_check_, &QCheckBox::toggled, this, [this](bool)
            { emit monitorSelected(currentBus(), forceEnabled()); });
    connect(mute_btn_, &QPushButton::clicked, this, [this](bool checked)
            {
        if (updating_ui_ || currentBus().isEmpty()) {
            return;
        }
        muted_ = checked;
        mute_btn_->setText(checked ? QStringLiteral("Muted") : QStringLiteral("Unmuted"));
        emit vcpChangeRequested(currentBus(), ddc::kVcpMute,
                                checked ? ddc::kMuteOn : ddc::kMuteOff, forceEnabled()); });
    connect(input_combo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx)
            {
        if (updating_ui_ || idx < 0 || currentBus().isEmpty()) {
            return;
        }
        emit vcpChangeRequested(currentBus(), ddc::kVcpInputSource,
                                input_combo_->itemData(idx).toInt(), forceEnabled()); });
    connect(preset_combo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx)
            {
        if (updating_ui_ || idx < 0 || currentBus().isEmpty()) {
            return;
        }
        emit vcpChangeRequested(currentBus(), ddc::kVcpColorPreset,
                                preset_combo_->itemData(idx).toInt(), forceEnabled()); });
    connect(save_btn_, &QPushButton::clicked, this, [this]()
            {
        if (!currentBus().isEmpty()) {
            status_label_->setText(QStringLiteral("Saving to monitor NVRAM…"));
            emit saveRequested(currentBus(), forceEnabled());
        } });
    connect(info_btn, &QPushButton::clicked, this, [this]()
            {
        hide();
        emit displayInfoRequested(); });
}

ControlPopup::SliderRow ControlPopup::makeSliderRow(const QString &label,
                                                    std::uint8_t vcp_code,
                                                    QWidget *parent)
{
    SliderRow row;
    row.vcp_code = vcp_code;
    row.container = new QWidget(parent);
    auto *layout = new QVBoxLayout(row.container);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);

    auto *head = new QHBoxLayout();
    head->addWidget(new QLabel(label, row.container));
    head->addStretch();
    row.value_label = new QLabel(QStringLiteral("—"), row.container);
    head->addWidget(row.value_label);
    layout->addLayout(head);

    row.slider = new QSlider(Qt::Horizontal, row.container);
    row.slider->setRange(0, 100);
    layout->addWidget(row.slider);

    row.wheel_timer = new QTimer(row.container);
    row.wheel_timer->setSingleShot(true);
    row.wheel_timer->setInterval(150);

    // Send on release during pointer drags; coalesce non-drag wheel/arrow edits with a short timer.
    connect(row.slider, &QSlider::valueChanged, this, [this, row](int value)
            {
        row.value_label->setText(QString::number(value));
        if (updating_ui_) {
            return;
        }
        if (!row.slider->isSliderDown()) {
            row.wheel_timer->start();
        } });
    connect(row.slider, &QSlider::sliderReleased, this, [this, row]()
            {
        if (updating_ui_) {
            return;
        }
        row.wheel_timer->stop();
        emitSliderValue(row); });
    connect(row.wheel_timer, &QTimer::timeout, this, [this, row]()
            {
        if (!updating_ui_) {
            emitSliderValue(row);
        } });

    return row;
}

void ControlPopup::emitSliderValue(const SliderRow &row)
{
    const QString bus = currentBus();
    if (bus.isEmpty())
    {
        return;
    }
    emit vcpChangeRequested(bus, row.vcp_code, row.slider->value(), forceEnabled());
}

void ControlPopup::setDisplays(const QVector<ddc::DisplayInfo> &displays)
{
    const QString prev_bus = currentBus();
    updating_ui_ = true;
    monitor_combo_->clear();
    int restore_idx = 0;
    for (int i = 0; i < displays.size(); ++i)
    {
        const auto &d = displays[i];
        const QString bus = QString::fromStdString(d.bus_path);
        monitor_combo_->addItem(QString::fromStdString(d.display_label()), bus);
        if (!prev_bus.isEmpty() && bus == prev_bus)
        {
            restore_idx = i;
        }
    }
    if (displays.isEmpty())
    {
        monitor_combo_->addItem(QStringLiteral("No external display found"), QString());
        brightness_.container->setVisible(false);
        contrast_.container->setVisible(false);
        rgb_hint_label_->setVisible(false);
        gain_red_.container->setVisible(false);
        gain_green_.container->setVisible(false);
        gain_blue_.container->setVisible(false);
        volume_.container->setVisible(false);
        mute_row_->setVisible(false);
        input_row_->setVisible(false);
        preset_row_->setVisible(false);
        save_btn_->setEnabled(false);
        status_label_->setText(QStringLiteral("No connected external DDC/CI display found."));
    }
    else
    {
        monitor_combo_->setCurrentIndex(restore_idx);
        save_btn_->setEnabled(true);
    }
    updating_ui_ = false;
    if (!displays.isEmpty())
    {
        emit monitorSelected(currentBus(), forceEnabled());
    }
}

void ControlPopup::applySliderFeature(SliderRow &row, const FeatureState &st)
{
    row.container->setVisible(st.supported);
    if (!st.supported)
    {
        return;
    }
    const int max_val = st.max_value > 0 ? static_cast<int>(st.max_value) : 100;
    row.slider->setRange(0, max_val);
    row.slider->setValue(static_cast<int>(std::min<std::uint16_t>(st.current, static_cast<std::uint16_t>(max_val))));
    row.value_label->setText(QStringLiteral("%1 / %2").arg(st.current).arg(max_val));
}

void ControlPopup::applyState(const MonitorState &state)
{
    if (state.bus_path != currentBus())
    {
        return;
    }
    updating_ui_ = true;
    applySliderFeature(brightness_, state.brightness);
    applySliderFeature(contrast_, state.contrast);
    rgb_hint_label_->setVisible(state.gain_red.supported || state.gain_green.supported || state.gain_blue.supported);
    applySliderFeature(gain_red_, state.gain_red);
    applySliderFeature(gain_green_, state.gain_green);
    applySliderFeature(gain_blue_, state.gain_blue);
    applySliderFeature(volume_, state.volume);

    mute_row_->setVisible(state.mute.supported);
    if (state.mute.supported)
    {
        muted_ = (state.mute.current == ddc::kMuteOn);
        mute_btn_->setChecked(muted_);
        mute_btn_->setText(muted_ ? QStringLiteral("Muted") : QStringLiteral("Unmuted"));
    }

    input_row_->setVisible(state.input_source.supported);
    if (state.input_source.supported)
    {
        input_combo_->clear();
        const auto &vals = state.input_source.discrete_values;
        if (vals.empty())
        {
            input_combo_->addItem(
                QString::fromUtf8(ddc::input_source_name(state.input_source.current)),
                static_cast<int>(state.input_source.current));
        }
        else
        {
            int cur_idx = 0;
            for (std::size_t i = 0; i < vals.size(); ++i)
            {
                const QString label = QStringLiteral("%1 (%2)")
                                          .arg(QString::fromUtf8(ddc::input_source_name(vals[i])))
                                          .arg(QString::fromStdString(ddc::hex_byte(static_cast<std::uint8_t>(vals[i]))));
                input_combo_->addItem(label, static_cast<int>(vals[i]));
                if (vals[i] == state.input_source.current)
                {
                    cur_idx = static_cast<int>(i);
                }
            }
            input_combo_->setCurrentIndex(cur_idx);
        }
    }

    preset_row_->setVisible(state.color_preset.supported);
    if (state.color_preset.supported)
    {
        preset_combo_->clear();
        const auto &vals = state.color_preset.discrete_values;
        if (vals.empty())
        {
            preset_combo_->addItem(
                QString::fromUtf8(ddc::color_preset_name(state.color_preset.current)),
                static_cast<int>(state.color_preset.current));
        }
        else
        {
            int cur_idx = 0;
            for (std::size_t i = 0; i < vals.size(); ++i)
            {
                const QString label = QStringLiteral("%1 (%2)")
                                          .arg(QString::fromUtf8(ddc::color_preset_name(vals[i])))
                                          .arg(QString::fromStdString(ddc::hex_byte(static_cast<std::uint8_t>(vals[i]))));
                preset_combo_->addItem(label, static_cast<int>(vals[i]));
                if (vals[i] == state.color_preset.current)
                {
                    cur_idx = static_cast<int>(i);
                }
            }
            preset_combo_->setCurrentIndex(cur_idx);
        }
    }

    save_btn_->setEnabled(state.ok);
    if (state.ok)
    {
        const QString mccs = state.mccs_version.isEmpty() ? QString() : QStringLiteral(" · MCCS %1").arg(state.mccs_version);
        status_label_->setText(QStringLiteral("Ready (%1%2)").arg(state.bus_path, mccs));
    }
    else
    {
        status_label_->setText(state.error);
    }
    updating_ui_ = false;
}

void ControlPopup::showCommandStatus(bool ok, const QString &message)
{
    status_label_->setText(ok ? message : (QStringLiteral("Error: ") + message));
}

void ControlPopup::showNearCursor()
{
    adjustSize();
    const QPoint cursor = QCursor::pos();
    QScreen *screen = QGuiApplication::screenAt(cursor);
    if (screen == nullptr)
    {
        screen = QGuiApplication::primaryScreen();
    }
    QPoint pos = cursor - QPoint(width() / 2, height() + 12);
    if (screen != nullptr)
    {
        const QRect avail = screen->availableGeometry();
        pos.setX(std::clamp(pos.x(), avail.left() + 8, avail.right() - width() - 8));
        pos.setY(std::clamp(pos.y(), avail.top() + 8, avail.bottom() - height() - 8));
    }
    move(pos);
    show();
    raise();
    activateWindow();
}

QString ControlPopup::currentBus() const
{
    return monitor_combo_->currentData().toString();
}

bool ControlPopup::forceEnabled() const
{
    return force_check_->isChecked();
}

bool ControlPopup::event(QEvent *ev)
{
    if (ev->type() == QEvent::WindowDeactivate)
    {
        hide();
    }
    else if (ev->type() == QEvent::KeyPress)
    {
        auto *ke = static_cast<QKeyEvent *>(ev);
        if (ke->key() == Qt::Key_Escape)
        {
            hide();
            return true;
        }
    }
    return QWidget::event(ev);
}
