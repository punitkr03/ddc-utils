#include "info_window.hpp"
#include "popup.hpp"
#include "worker.hpp"

#include <QAction>
#include <QApplication>
#include <QColor>
#include <QDir>
#include <QIcon>
#include <QLockFile>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QStandardPaths>
#include <QSystemTrayIcon>
#include <QThread>

#include <memory>

namespace {

QIcon load_tray_icon() {
    QIcon embedded(QStringLiteral(":/icons/hdmi-ddc.svg"));
    if (!embedded.isNull()) {
        return embedded;
    }
    QIcon icon = QIcon::fromTheme(QStringLiteral("video-display"));
    if (!icon.isNull()) {
        return icon;
    }
    QPixmap pm(32, 32);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(QColor(0x25, 0x63, 0xEB));
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(3, 5, 26, 18, 4, 4);
    p.setBrush(QColor(0xE8, 0xF0, 0xFE));
    p.drawRect(6, 8, 20, 12);
    p.setBrush(QColor(0x25, 0x63, 0xEB));
    p.drawRect(13, 23, 6, 4);
    p.drawRoundedRect(9, 26, 14, 3, 1.5, 1.5);
    return QIcon(pm);
}

}

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("hdmi-ddc-tray"));
    app.setDesktopFileName(QStringLiteral("hdmi-ddc"));
    app.setQuitOnLastWindowClosed(false);
    const QIcon app_icon = load_tray_icon();
    app.setWindowIcon(app_icon);

    qRegisterMetaType<ddc::DisplayInfo>("ddc::DisplayInfo");
    qRegisterMetaType<QVector<ddc::DisplayInfo>>("QVector<ddc::DisplayInfo>");
    qRegisterMetaType<MonitorState>("MonitorState");
    qRegisterMetaType<MonitorTelemetry>("MonitorTelemetry");

    QString lock_dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (lock_dir.isEmpty()) {
        lock_dir = QDir::tempPath();
    }
    QLockFile lock(lock_dir + QStringLiteral("/hdmi-ddc-tray.lock"));
    if (!lock.tryLock(100)) {
        return 0;
    }

    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        QMessageBox::critical(nullptr,
                              QStringLiteral("HDMI DDC/CI"),
                              QStringLiteral("No system tray detected on this desktop session."));
        return 1;
    }

    auto* thread = new QThread(&app);
    auto* worker = new DdcWorker();
    worker->moveToThread(thread);
    QObject::connect(thread, &QThread::finished, worker, &QObject::deleteLater);

    ControlPopup popup;
    std::unique_ptr<DisplayInfoWindow> info_window;
    QVector<ddc::DisplayInfo> last_external_displays;

    auto open_info_window = [&]() {
        if (!info_window) {
            info_window = std::make_unique<DisplayInfoWindow>();
            QObject::connect(info_window.get(), &DisplayInfoWindow::refreshRequested,
                             worker, &DdcWorker::refreshDisplays);
            QObject::connect(info_window.get(), &DisplayInfoWindow::telemetryRequested,
                             worker, &DdcWorker::loadMonitorTelemetry);
            QObject::connect(worker, &DdcWorker::telemetryReady,
                             info_window.get(), &DisplayInfoWindow::applyTelemetry);
            info_window->setDisplays(last_external_displays);
        }
        info_window->show();
        info_window->raise();
        info_window->activateWindow();
        QMetaObject::invokeMethod(worker, "refreshDisplays",
                                  Qt::QueuedConnection,
                                  Q_ARG(bool, info_window->includeInternal()));
    };

    QObject::connect(&popup, &ControlPopup::monitorSelected,
                     worker, &DdcWorker::loadMonitorState);
    QObject::connect(&popup, &ControlPopup::vcpChangeRequested,
                     worker, &DdcWorker::setVcp);
    QObject::connect(&popup, &ControlPopup::saveRequested,
                     worker, &DdcWorker::saveSettings);
    QObject::connect(&popup, &ControlPopup::refreshRequested,
                     worker, [worker]() {
                         worker->refreshDisplays(false);
                     });
    QObject::connect(&popup, &ControlPopup::displayInfoRequested, &app, open_info_window);

    QObject::connect(worker, &DdcWorker::displaysReady, &app,
                     [&](const QVector<ddc::DisplayInfo>& displays) {
                         QVector<ddc::DisplayInfo> external_only;
                         for (const auto& d : displays) {
                             if (!d.is_internal) {
                                 external_only.push_back(d);
                             }
                         }
                         const bool ext_changed = (last_external_displays.size() != external_only.size());
                         last_external_displays = external_only;
                         if (popup.isVisible() || ext_changed) {
                             popup.setDisplays(external_only);
                         }
                         if (info_window && info_window->isVisible()) {
                             info_window->setDisplays(info_window->includeInternal() ? displays : external_only);
                         }
                     });
    QObject::connect(worker, &DdcWorker::stateReady, &popup, &ControlPopup::applyState);
    QObject::connect(worker, &DdcWorker::commandFinished, &popup,
                     [&popup](const QString& bus_path, int, bool ok, const QString& msg) {
                         if (bus_path == popup.currentBus()) {
                             popup.showCommandStatus(ok, msg);
                         }
                     });

    QSystemTrayIcon tray(app_icon);
    tray.setToolTip(QStringLiteral("HDMI DDC/CI Monitor Control"));

    auto* menu = new QMenu();
    auto* act_controls = menu->addAction(QStringLiteral("Controls…"));
    auto* act_info = menu->addAction(QStringLiteral("Display Info…"));
    auto* act_refresh = menu->addAction(QStringLiteral("Refresh Monitors"));
    menu->addSeparator();
    auto* act_quit = menu->addAction(QStringLiteral("Quit"));

    QObject::connect(act_controls, &QAction::triggered, &app, [&]() {
        popup.showNearCursor();
        QMetaObject::invokeMethod(worker, "refreshDisplays",
                                  Qt::QueuedConnection,
                                  Q_ARG(bool, false));
    });
    QObject::connect(act_info, &QAction::triggered, &app, open_info_window);
    QObject::connect(act_refresh, &QAction::triggered, worker, [worker]() {
        worker->refreshDisplays(false);
    });
    QObject::connect(act_quit, &QAction::triggered, &app, &QApplication::quit);

    QObject::connect(&tray, &QSystemTrayIcon::activated, &app,
                     [&](QSystemTrayIcon::ActivationReason reason) {
                         if (reason == QSystemTrayIcon::Trigger) {
                             if (popup.isVisible()) {
                                 popup.hide();
                             } else {
                                 popup.showNearCursor();
                                 QMetaObject::invokeMethod(worker, "refreshDisplays",
                                                           Qt::QueuedConnection,
                                                           Q_ARG(bool, false));
                             }
                         }
                     });

    tray.setContextMenu(menu);
    tray.show();

    thread->start();
    QMetaObject::invokeMethod(worker, "refreshDisplays",
                              Qt::QueuedConnection,
                              Q_ARG(bool, false));

    const int rc = app.exec();
    thread->quit();
    thread->wait();
    delete menu;
    return rc;
}
