#include "monitor.hpp"
#include "validation.hpp"
#include <QHostAddress>
#include <QNetworkInterface>
#include <QUdpSocket>
#include <QtWidgets>
#include <array>
using Obj = QJsonObject;
using Arr = QJsonArray;
class Grid final : public QWidget {
  public:
    Arr values;
    int columns = 32;
    Grid() {
        setMouseTracking(true);
        setMinimumSize(380, 220);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }
    int rows() const { return 512 / columns; }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        double w = double(width()) / columns, h = double(height()) / rows();
        auto font = p.font();
        font.setPixelSize(qBound(8, int(qMin(w / 2.1, h * .52)), 14));
        p.setFont(font);
        for (int i = 0; i < 512; ++i) {
            int v = values.at(i).toInt();
            QRectF r(i % columns * w, i / columns * h, w - 2, h - 2);
            QColor color = palette().color(QPalette::Text);
            color.setAlpha(21);
            if (v)
                color = QColor::fromHsv(184 - v / 7, 170, 95 + v * 160 / 255);
            p.fillRect(r, color);
            if (w >= 17 && h >= 13 && values.size()) {
                p.setPen(v > 100 ? QColor("#08262a") : v ? Qt::white : palette().color(QPalette::Text));
                p.drawText(r, Qt::AlignCenter, QString::number(v));
            }
        }
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        int i =
            int(e->position().x() * columns / width()) + columns * int(e->position().y() * rows() / height());
        if (i >= 0 && i < values.size())
            QToolTip::showText(e->globalPosition().toPoint(),
                               QString("CH %1    •    %2 / 255").arg(i + 1).arg(values.at(i).toInt()), this);
    }
};
class Window final : public QMainWindow {
    QSettings prefs;
    bool de = prefs.value("de", QLocale::system().language() == QLocale::German).toBool();
    QString t(const char *en, const char *german) const { return QString::fromUtf8(de ? german : en); }
    QString root = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    QString program = QCoreApplication::applicationDirPath() + "/OpenDMXBridge"
#ifdef Q_OS_WIN
                      + ".exe"
#endif
        ;
    QProcess engine, probe;
    QTimer clock;
    QElapsedTimer period, watchdog;
    QSystemTrayIcon tray;
    QPlainTextEdit *logs = new QPlainTextEdit;
    QPlainTextEdit *diagnostics = new QPlainTextEdit;
    QLabel *checks = new QLabel;
    QListWidget *nav = new QListWidget;
    QStackedWidget *pages = new QStackedWidget;
    QLabel *state = new QLabel;

    QLabel *title = new QLabel;
    QPushButton *start = new QPushButton;
    QPushButton *blackout = new QPushButton("Blackout");
    QComboBox *backend = new QComboBox, *ip = new QComboBox, *loss = new QComboBox, *selected = new QComboBox;
    QLineEdit *name = new QLineEdit;
    QSpinBox *device = spin(0, 255), *port = spin(1, 65535), *fps = spin(1, 60), *timeout = spin(50, 3600000),
             *fade = spin(1, 3600000);
    QSpinBox *channel = spin(1, 512), *value = spin(0, 255), *seconds = spin(1, 300);
    std::array<QSpinBox *, 2> address{};
    std::array<QCheckBox *, 2> enabled{};
    std::array<QLabel *, 4> metrics{};
    std::array<QLabel *, 2> activity{};
    std::array<Grid *, 2> grids{};
    Grid *monitor = new Grid;
    Obj config, last;
    QString previous;
    bool pending = false, stopping = false;
    qint64 packets = 0, updates = 0;
    static QSpinBox *spin(int lo, int hi) {
        auto *x = new QSpinBox;
        x->setRange(lo, hi);
        return x;
    }
    QVBoxLayout *page(QString text) {
        nav->addItem(text);
        auto w = new QWidget;
        pages->addWidget(w);
        auto l = new QVBoxLayout(w);
        l->setContentsMargins(0, 0, 0, 0);
        l->setSpacing(12);
        return l;
    }
    QLabel *label(QString s) {
        auto l = new QLabel(s);
        l->setWordWrap(true);
        l->setTextFormat(Qt::PlainText);
        return l;
    }
    QPushButton *button(QString s, std::function<void()> action) {
        auto b = new QPushButton(s);
        connect(b, &QPushButton::clicked, this, [action] { action(); });
        return b;
    }
    void log(QString s) {
        if (!s.isEmpty())
            logs->appendPlainText(QTime::currentTime().toString("HH:mm:ss  ") + s);
    }
    void theme(bool dark) {
        prefs.setValue("dark", dark);
        auto bg = dark ? "#10151d" : "#eef2f6", card = dark ? "#1b2431" : "#ffffff",
             fg = dark ? "#e6edf6" : "#162438", muted = dark ? "#a0b0c6" : "#495e76",
             line = dark ? "#344156" : "#ced9e4";
        qApp->setStyleSheet(QString(R"(
QWidget{color:%1;font-size:14px;}
QMainWindow,QStackedWidget,QToolTip{background:%2;}
QListWidget,QFrame#card,QPlainTextEdit,QTreeWidget{background:%3;border:1px solid %5;border-radius:10px;}
QListWidget{padding:7px;outline:none;}
QListWidget::item{padding:8px 8px;border-radius:6px;}
QListWidget::item:selected,QPushButton#primary{background:#38d6b3;color:#092922;font-weight:600;}
QPushButton,QComboBox,QSpinBox,QLineEdit{background:%3;border:1px solid %5;border-radius:6px;padding:7px 12px;}
QPushButton:hover{border-color:#28ba9b;}
QPushButton:checked{background:#bf3655;color:white;}
QPushButton:disabled{color:%4;}
QLabel#heading{font-weight:700;font-size:24px;}
QLabel#muted{color:%4;font-size:13px;}
QLabel#metric{font-size:21px;font-weight:600;}
QHeaderView::section{background:%3;color:%4;padding:8px;border:none;}
QTreeWidget::item{padding:6px;}
QComboBox QAbstractItemView{background:%3;color:%1;}
)")
                                .arg(fg, bg, card, muted, line));
    }
    Performance *performance = new Performance(de);
    Sources *sources = new Sources(de);
    QSpinBox *guardTime = spin(1000, 60000);
    QPushButton *showLock = new QPushButton(t("Show mode", "Show-Modus"));
    QPushButton *suggest = nullptr, *setupMock = nullptr, *restoreButton = nullptr, *rollback = nullptr;
    QLabel *guide = label(""), *discoveryNote = label(""), *backupStatus = label("");
    bool locked = false;
    enum Page {
        Dash,
        Perf,
        Senders,
        Assistant,
        Hardware,
        Network,
        Mapping,
        Monitor,
        Diagnostics,
        Settings,
        Backup,
        Logs,
        About
    };
    void setLocked(bool on) {
        locked = on;
        showLock->setChecked(on);
        showLock->setText(on ? t("Unlock show", "Show entsperren") : t("Show mode", "Show-Modus"));
        for (int i : {Assistant, Hardware, Network, Mapping, Diagnostics, Settings, Backup}) {
            pages->widget(i)->setEnabled(!on);
            nav->item(i)->setFlags(on ? Qt::NoItemFlags : Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        }
        start->setEnabled(!on && !stopping);
        suggest->setEnabled(!on && !sources->proposal.isEmpty());
        if (on)
            nav->setCurrentRow(Dash);
        log(on ? t("Show locked", "Show gesperrt") : t("Show unlocked", "Show entsperrt"));
    }
    void applyProposal() {
        if (locked || engine.state() != QProcess::Running || sources->proposal.isEmpty())
            return;
        auto list = sources->proposal;
        for (int i = 0; i < list.size(); ++i) {
            address[i]->setValue(list[i]);
            enabled[i]->setChecked(true);
        }
        nav->setCurrentRow(Mapping);
    }
    void refreshTools(const Obj &s) {
        sources->refresh(s);
        auto p = sources->proposal;
        auto msg = t("Waiting for ArtDmx • choose manually if more than two universes are active.",
                     "Warte auf ArtDmx • bei mehr als zwei aktiven Universen manuell zuordnen.");
        if (sources->conflict)
            msg = t("Multiple sources on one universe. Resolve the conflict first.",
                    "Mehrere Sender auf einem Universum. Zuerst den Konflikt beheben.");
        else if (!p.isEmpty()) {
            msg = QString(t("Suggestion: OUT 1 ← %1", "Vorschlag: OUT 1 ← %1")).arg(p[0]);
            if (p.size() == 2)
                msg += QString("    /    OUT 2 ← %1").arg(p[1]);
            else
                msg += t("   •   OUT 2 unchanged", "   •   OUT 2 unverändert");
        }
        discoveryNote->setText(msg + "    •    " + QString::number(s["evictions"].toInteger()) +
                               t(" replaced", " ersetzt"));
        suggest->setEnabled(!locked && !p.isEmpty());
        QStringList steps;
        steps << (s["network"].toString().startsWith("UDP ") ? "✓  " : "×  ") + s["network"].toString()
              << (s["online"].toBool() ? "✓  " : "×  ") + s["backend"].toString();
        for (int i = 0; i < 2; ++i) {
            auto b = s["outputs"].toArray().at(i).toObject();
            auto age = b["age"].toInteger(-1);
            bool live = age >= 0 && age < s["timeout"].toInt();
            steps << QString("%1  OUT %2   /   Art-Net %3   /   %4 RX   /   %5 TX")
                         .arg(!s["enabled"].toArray().at(i).toBool() ? "—"
                              : live                                 ? "✓"
                                                                     : "…")
                         .arg(i + 1)
                         .arg(s["address"].toArray().at(i).toInt())
                         .arg(b["accepted"].toInteger())
                         .arg(b["updates"].toInteger());
        }
        guide->setText(steps.join("\n"));
    }
    void addTools() {
        page("Performance")->addWidget(performance);
        auto src = page(t("Art-Net sources", "Art-Net-Quellen"));
        src->addWidget(label(t("Last 64 IP / universe pairs • live for 3 seconds • includes unmapped data",
                               "Letzte 64 IP-/Universum-Paare • 3 Sekunden aktiv • auch ohne Zuordnung")));
        src->addWidget(sources, 1);
        src->addWidget(discoveryNote);
        suggest = button(t("Review suggested patch", "Vorschlag prüfen"), [this] { applyProposal(); });
        src->addWidget(suggest);
        auto wiz = page(t("Connection setup", "Verbindungsassistent"));
        wiz->addWidget(label(t(
            "1   Start in simulation. Stop any other local bridge or simulator using port 6454.",
            "1   In der Simulation starten. Andere lokale Bridges oder Simulatoren auf Port 6454 stoppen.")));
        setupMock = button(
            t("Start local mock • 127.0.0.1:6454", "Lokale Simulation starten • 127.0.0.1:6454"), [this] {
                if (engine.state() != QProcess::NotRunning || locked)
                    return;
                backend->setCurrentIndex(0);
                ip->setCurrentText("127.0.0.1");
                port->setValue(qApp->arguments().contains("--smoke") ? 36458 : 6454);
                for (int i = 0; i < 2; ++i) {
                    address[i]->setValue(i);
                    enabled[i]->setChecked(true);
                }
                toggle();
            });
        wiz->addWidget(setupMock);
        wiz->addWidget(
            label(t("2   In Amadeus choose Art-Net, node 127.0.0.1, UDP 6454, first universe 0. Send a "
                    "fixture test on each universe. For a LAN sender set the local adapter first.",
                    "2   In Amadeus Art-Net, Node 127.0.0.1, UDP 6454 und erstes Universum 0 wählen. Auf "
                    "beiden Universen eine Lampe testen. Für LAN zuerst den lokalen Adapter einstellen.")));
        auto actions = new QHBoxLayout;
        wiz->addLayout(actions);
        actions->addWidget(button(t("Network", "Netzwerk"), [this] { nav->setCurrentRow(Network); }));
        actions->addWidget(
            button(t("Detect universes", "Universen erkennen"), [this] { nav->setCurrentRow(Senders); }));
        guide->setObjectName("metric");
        wiz->addWidget(guide);
        wiz->addWidget(label(t("3   Check both RX and TX counters. If addresses differ, review Sources and "
                               "apply the mapping. For real output stop simulation, isolate fixtures, run "
                               "SDK diagnostics and select USB under Hardware.",
                               "3   RX und TX prüfen. Bei abweichenden Adressen unter Quellen die Zuordnung "
                               "prüfen und anwenden. Für echte Ausgabe Simulation stoppen, Scheinwerfer "
                               "trennen, SDK prüfen und unter Hardware USB wählen.")));
        wiz->addWidget(
            button(t("SDK diagnostics", "SDK-Diagnose"), [this] { nav->setCurrentRow(Diagnostics); }));
        wiz->addWidget(
            button(t("Select interface", "Interface auswählen"), [this] { nav->setCurrentRow(Hardware); }));
        wiz->addStretch();
    }
    static void writeJson(const QString &path, const QByteArray &bytes) {
        bridge::validateConfig(bytes.toStdString());
        QSaveFile f(path);
        if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size() || !f.commit())
            throw std::runtime_error(f.errorString().toStdString());
    }
    void restore(const QString &path) {
        if (path.isEmpty() || locked || engine.state() != QProcess::NotRunning ||
            probe.state() != QProcess::NotRunning)
            return;
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly) || file.size() > 1024 * 1024)
            throw std::runtime_error("Cannot read configuration (max 1 MiB)");
        auto incoming = file.readAll();
        file.close();
        bridge::validateConfig(incoming.toStdString());
        auto previousBytes = QJsonDocument(currentConfig()).toJson();
        writeJson(root + "/previous.json", previousBytes);
        writeJson(root + "/config.json", incoming);
        readConfig();
        backupStatus->setText(
            t("Restored. Output remains stopped.", "Wiederhergestellt. Ausgabe bleibt gestoppt."));
        log(backupStatus->text());
    }
    void addBackup() {
        auto box = page(t("Backup", "Sicherung"));
        box->addWidget(
            label(t("Back up network, interface, mapping, watchdog and failsafe scene as JSON. Restore only "
                    "while stopped. The previous configuration is saved automatically.",
                    "Netzwerk, Interface, Zuordnung, Watchdog und Ausfallszene als JSON sichern. Nur im "
                    "Stopp wiederherstellen. Die vorherige Konfiguration wird automatisch gesichert.")));
        box->addWidget(button(t("Export JSON", "JSON exportieren"), [this] {
            auto path = QFileDialog::getSaveFileName(
                this, "Backup", "OpenDMXBridge-" + QDate::currentDate().toString(Qt::ISODate) + ".json",
                "JSON (*.json)");
            if (path.isEmpty())
                return;
            try {
                writeJson(path, QJsonDocument(currentConfig()).toJson());
                backupStatus->setText(path);
            } catch (std::exception &e) {
                backupStatus->setText(e.what());
            }
        }));
        auto ask = [this](QString path) {
            if (path.isEmpty())
                return;
            if (QMessageBox::question(this, "Backup",
                                      t("Restore configuration? Check the selected backend before starting.",
                                        "Konfiguration wiederherstellen? Vor dem Start das Backend prüfen."),
                                      QMessageBox::Yes | QMessageBox::No,
                                      QMessageBox::No) != QMessageBox::Yes)
                return;
            try {
                restore(path);
            } catch (std::exception &e) {
                backupStatus->setText(e.what());
            }
        };
        restoreButton = button(t("Import JSON", "JSON importieren"), [this, ask] {
            ask(QFileDialog::getOpenFileName(this, "Backup", {}, "JSON (*.json)"));
        });
        rollback = button(t("Restore previous configuration", "Vorherige Konfiguration wiederherstellen"),
                          [this, ask] { ask(root + "/previous.json"); });
        box->addWidget(restoreButton);
        box->addWidget(rollback);
        box->addWidget(backupStatus);
        box->addStretch();
    }
    Obj currentConfig() const {
        Obj config = this->config;
        config["watchdogMs"] = guardTime->value();
        config["name"] = name->text();
        config["ip"] = ip->currentText();
        config["mock"] = backend->currentIndex() == 0;
        config["device"] = device->value();
        config["port"] = port->value();
        config["timeout"] = timeout->value();
        config["fade"] = fade->value();
        config["fps"] = fps->value();
        config["loss"] = loss->currentData().toString();
        config["address"] = Arr{address[0]->value(), address[1]->value()};
        config["enabled"] = Arr{enabled[0]->isChecked(), enabled[1]->isChecked()};
        return config;
    }
    void persist() {
        auto candidate = currentConfig();
        writeJson(root + "/config.json", QJsonDocument(candidate).toJson());
        config = candidate;
    }
    bool save() {
        try {
            persist();
            return true;
        } catch (std::exception &e) {
            QMessageBox::warning(this, "OpenDMXBridge", e.what());
            return false;
        }
    }
    void command(Obj obj) {
        if (engine.state() == QProcess::Running)
            engine.write(QJsonDocument(obj).toJson(QJsonDocument::Compact) + "\n");
    }
    void toggle() {
        if (locked)
            return;
        if (engine.state() != QProcess::NotRunning) {
            stopping = true;
            clock.stop();
            command({{"stop", true}});
            engine.closeWriteChannel();
            start->setEnabled(false);
            QTimer::singleShot(5000, this, [this] {
                if (stopping) {
                    log("SDK stop timeout");
                    engine.kill();
                }
            });
            return;
        }
        if (probe.state() != QProcess::NotRunning || !save())
            return;
        if (!config["mock"].toBool() &&
            QMessageBox::question(this, "USB",
                                  t("Enable real DMX output? Incoming data may move fixtures.",
                                    "Echte DMX-Ausgabe einschalten? Empfangene Werte können Geräte bewegen."),
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        stopping = false;
        pending = false;
        packets = updates = 0;
        previous.clear();
        last = {};
        engine.setWorkingDirectory(root);
        state->setText(t("Starting bridge…", "Bridge startet…"));
        engine.start(program, {"--config", "config.json", "--control"});
    }
    void updateState(Obj s) {
        pending = false;
        if (s.contains("error")) {
            log(s["error"].toString());
            state->setText(s["error"].toString());
            return;
        }
        last = s;
        refreshTools(s);
        QString status = s["network"].toString() + "   /   " + s["backend"].toString();
        if (s["workerAge"].toInteger() > std::max(1100, s["watchdogMs"].toInt() / 2) && s["online"].toBool())
            status += t("   •   Worker stalled", "   •   Ausgabe blockiert");
        if (s["testing"].toInt())
            status += QString("   •   TEST %1").arg(s["testing"].toInt());
        state->setText(status);
        int accepted = s["testsAccepted"].toInt();
        checks->setText(QString("%1    7 · OUT 1  %2      8 · OUT 2  %3      9 · OUT 1+2  %4")
                            .arg(s["mock"].toBool() ? "Mock" : "SDK")
                            .arg(accepted & 1 ? "✓" : "—")
                            .arg(accepted & 2 ? "✓" : "—")
                            .arg(accepted & 4 ? "✓" : "—"));
        if (previous != status) {
            log(status);
            previous = status;
        }
        auto out = s["outputs"].toArray();
        auto frames = s["values"].toArray();
        qint64 u = 0;
        double latency = -1;
        for (int i = 0; i < 2; ++i) {
            auto b = out.at(i).toObject();
            u += b["updates"].toInteger();
            latency = qMax(latency, b["latency"].toDouble(-1));
            auto age = b["age"].toInteger(-1);
            activity[i]->setText(QString("OUT %1    /    %2     •     %3 RX     •     %4 TX     •     %5")
                                     .arg(i + 1)
                                     .arg(age < 0                      ? "—"
                                          : age < s["timeout"].toInt() ? t("Live", "Aktiv")
                                                                       : t("Timeout", "Ausfall"))
                                     .arg(b["accepted"].toInteger())
                                     .arg(b["updates"].toInteger())
                                     .arg(age < 0 ? "—" : QString::number(age) + " ms"));
            grids[i]->values = frames.at(i).toArray();
            grids[i]->update();
        }
        monitor->values = out.at(selected->currentIndex()).toObject()["last"].toArray();
        monitor->update();
        if (period.elapsed() >= 1000) {
            auto ms = period.restart();
            performance->sample(s, ms);
            auto p = s["packets"].toInteger();
            metrics[0]->setText(QString::number((p - packets) * 1000. / ms, 'f', 1));
            metrics[1]->setText(QString::number((u - updates) * 1000. / ms, 'f', 1));
            packets = p;
            updates = u;
        }
        metrics[2]->setText(latency < 0 ? "—" : QString::number(latency, 'f', 2) + " ms");
        metrics[3]->setText(QString::number(s["invalid"].toInteger()));
        blackout->setChecked(s["blackout"].toBool());
    }
    void idle() {
        if (locked)
            setLocked(false);
        showLock->setEnabled(false);
        setupMock->setEnabled(true);
        restoreButton->setEnabled(true);
        rollback->setEnabled(true);
        sources->refresh({});
        suggest->setEnabled(false);
        guide->setText(t("Waiting for Start", "Warte auf Start"));
        discoveryNote->setText(
            t("Start the bridge to discover senders.", "Bridge starten, um Sender zu erkennen."));
        checks->clear();
        clock.stop();
        stopping = false;
        start->setText("Start");
        start->setEnabled(true);
        blackout->setEnabled(false);
        blackout->setChecked(false);
        state->setText(t("Stopped", "Gestoppt"));
        backend->setEnabled(true);
        for (auto l : metrics)
            l->setText("—");
        for (auto l : activity)
            l->setText("—");
        for (auto g : grids) {
            g->values = {};
            g->update();
        }
        monitor->values = {};
        monitor->update();
    }
    void readConfig() {
        QFile f(root + "/config.json");
        if (f.open(QIODevice::ReadOnly)) {
            auto data = f.readAll();
            try {
                bridge::validateConfig(data.toStdString());
                config = QJsonDocument::fromJson(data).object();
            } catch (std::exception &error) {
                auto copy = root + "/invalid-" +
                            QDateTime::currentDateTimeUtc().toString("yyyyMMdd-hhmmsszzz") + ".json";
                if (!QFile::copy(f.fileName(), copy))
                    throw;
                config = {};
                log(QString::fromUtf8(error.what()) + " • " + copy);
                QMessageBox::warning(
                    this, "Config",
                    t("Invalid configuration saved to ", "Ungültige Konfiguration gesichert unter ") + copy);
            }
        }
        name->setText(config["name"].toString("OpenDMXBridge"));
        ip->setCurrentText(config["ip"].toString("127.0.0.1"));
        guardTime->setValue(config["watchdogMs"].toInt(5000));
        device->setValue(config["device"].toInt());
        backend->setCurrentIndex(config["mock"].toBool(true) ? 0 : 1);
        port->setValue(config["port"].toInt(6454));
        fps->setValue(config["fps"].toInt(40));
        timeout->setValue(config["timeout"].toInt(2000));
        fade->setValue(config["fade"].toInt(1000));
        loss->setCurrentIndex(qMax(0, loss->findData(config["loss"].toString("hold"))));
        for (int i = 0; i < 2; ++i) {
            address[i]->setValue(config["address"].toArray().at(i).toInt(i));
            enabled[i]->setChecked(config["enabled"].toArray().at(i).toBool(true));
        }
    }
    void diagnose(bool open) {
        if (engine.state() != QProcess::NotRunning || probe.state() != QProcess::NotRunning) {
            diagnostics->appendPlainText(t("Stop the bridge first.", "Zuerst die Bridge stoppen."));
            return;
        }
        if (!save())
            return;
        diagnostics->clear();
        probe.setWorkingDirectory(root);
        probe.start(program, {"--config", "config.json", open ? "--diagnose" : "--list-devices"});
    }
    void closeEvent(QCloseEvent *e) override {
        if (locked) {
            e->ignore();
            state->setText(t("Unlock show first", "Zuerst Show entsperren"));
            return;
        }
        if (!save()) {
            e->ignore();
            return;
        }
        if (engine.state() != QProcess::NotRunning) {
            command({{"stop", true}});
            engine.closeWriteChannel();
            if (!engine.waitForFinished(4500)) {
                engine.kill();
                engine.waitForFinished(1000);
            }
        }
        if (probe.state() != QProcess::NotRunning) {
            probe.kill();
            probe.waitForFinished(1000);
        }
        e->accept();
    }
    void changeEvent(QEvent *e) override {
        if (e->type() == QEvent::WindowStateChange && isMinimized() && tray.isVisible())
            QTimer::singleShot(0, this, &QWidget::hide);
        QMainWindow::changeEvent(e);
    }

#ifdef DESKTOP_ACCEPTANCE
#include "../tests/desktop.inc"
#endif
  public:
    Window() {
        setWindowTitle("OpenDMXBridge");
        resize(1140, 825);
        QDir().mkpath(root);
        QPixmap mark(64, 64);
        mark.fill(Qt::transparent);
        QPainter painter(&mark);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setBrush(QColor("#38d6b3"));
        painter.setPen(Qt::NoPen);
        painter.drawRoundedRect(0, 0, 64, 64, 16, 16);
        painter.setPen(QPen(QColor("#132333"), 6, Qt::SolidLine, Qt::RoundCap));
        for (int i = 0; i < 4; ++i)
            painter.drawLine(14 + i * 12, 45, 14 + i * 12, 16 + (i * 13) % 21);
        painter.end();
        setWindowIcon(QIcon(mark));
        auto body = new QWidget;
        setCentralWidget(body);
        auto row = new QHBoxLayout(body);
        row->setContentsMargins(18, 18, 18, 18);
        row->setSpacing(22);
        auto side = new QVBoxLayout;
        row->addLayout(side);
        auto logo = label("OpenDMX\nBridge");
        logo->setObjectName("heading");
        side->addWidget(logo);
        nav->setFixedWidth(204);
        side->addWidget(nav);
        side->addWidget(label("v0.2   /   Art-Net™"));
        auto main = new QVBoxLayout;
        row->addLayout(main, 1);
        auto top = new QHBoxLayout;
        main->addLayout(top);
        title->setObjectName("heading");
        top->addWidget(title, 1);
        start->setObjectName("primary");
        top->addWidget(showLock);
        showLock->setCheckable(true);
        connect(showLock, &QPushButton::clicked, this, [this](bool on) {
            if (on && last["testing"].toInt()) {
                showLock->setChecked(false);
                state->setText(t("End manual test first", "Manuellen Test zuerst beenden"));
                return;
            }
            if (!on && QMessageBox::question(
                           this, "Show", t("Unlock output controls?", "Ausgabesteuerung entsperren?"),
                           QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
                showLock->setChecked(true);
                return;
            }
            setLocked(on);
        });
        top->addWidget(start);
        blackout->setCheckable(true);
        top->addWidget(blackout);
        state->setObjectName("muted");
        state->setWordWrap(true);
        state->setTextFormat(Qt::PlainText);
        main->addWidget(state);
        main->addWidget(pages, 1);
        auto dash = page("Dashboard");
        auto cards = new QHBoxLayout;
        dash->addLayout(cards);
        QStringList headers = {t("Packets / s", "Pakete / s"), t("Updates / s  Σ", "Updates / s  Σ"),
                               t("RX → worker", "RX → Ausgabe"), t("Invalid", "Ungültig")};
        for (int i = 0; i < 4; ++i) {
            auto frame = new QFrame;
            frame->setObjectName("card");
            auto box = new QVBoxLayout(frame);
            auto header = label(headers[i]);
            header->setObjectName("muted");
            box->addWidget(header);
            metrics[i] = new QLabel;
            metrics[i]->setObjectName("metric");
            box->addWidget(metrics[i]);
            cards->addWidget(frame, 1);
        }
        for (int i = 0; i < 2; ++i) {
            activity[i] = new QLabel;
            dash->addWidget(activity[i]);
            grids[i] = new Grid;
            dash->addWidget(grids[i], 1);
        }
        addTools();
        auto hw = page("Hardware");
        backend->addItems({"Mock  /  Simulation", "Chromateq USB  /  LIVE"});
        auto hardware = new QFormLayout;
        hw->addLayout(hardware);
        hardware->addRow("Backend", backend);
        hardware->addRow(t("Device index", "Geräteindex"), device);
        hw->addWidget(
            label(t("Opening an index may also open earlier devices. Connect only the intended interface. No "
                    "serial or model API.",
                    "Beim Öffnen können frühere Geräte ebenfalls geöffnet werden. Nur das gewünschte "
                    "Interface anschließen. Keine Seriennummer oder Modellabfrage im SDK.")));
        hw->addWidget(button(t("List USB devices", "USB-Geräte auflisten"), [this] {
            nav->setCurrentRow(Diagnostics);
            diagnose(false);
        }));
        hw->addStretch();
        auto net = page(t("Network", "Netzwerk"));
        auto nf = new QFormLayout;
        net->addLayout(nf);
        ip->setEditable(true);
        ip->addItems({"127.0.0.1", "0.0.0.0"});
        for (auto iface : QNetworkInterface::allInterfaces())
            for (auto item : iface.addressEntries())
                if (item.ip().protocol() == QAbstractSocket::IPv4Protocol &&
                    ip->findText(item.ip().toString()) < 0) {
                    ip->addItem(item.ip().toString());
                    ip->setItemData(ip->count() - 1, iface.humanReadableName(), Qt::ToolTipRole);
                }
        nf->addRow(t("Node name", "Node-Name"), name);
        nf->addRow("IPv4", ip);
        nf->addRow("UDP", port);
        net->addWidget(label(t("Loopback for local Amadeus. For broadcast on an isolated LAN use 0.0.0.0. "
                               "Restart the bridge after changes.",
                               "Loopback für Amadeus auf diesem PC. Für Broadcast im isolierten LAN 0.0.0.0 "
                               "wählen. Bridge nach Änderungen neu starten.")));
        net->addStretch();
        auto map = page(t("Universe mapping", "Zuordnung"));
        for (int i = 0; i < 2; ++i) {
            auto line = new QHBoxLayout;
            map->addLayout(line);
            enabled[i] = new QCheckBox(QString("DMX %1").arg(i + 1));
            line->addWidget(enabled[i]);
            line->addWidget(label("Art-Net Port-Address"));
            address[i] = spin(0, 32767);
            line->addWidget(address[i]);
        }
        map->addWidget(button(t("Apply mapping", "Zuordnung anwenden"), [this] {
            if (save())
                command({{"address", config["address"]}, {"enabled", config["enabled"]}});
        }));
        map->addStretch();
        auto mon = page("DMX Monitor");
        selected->addItems({"OUT 1", "OUT 2"});
        mon->addWidget(label(
            t("Last received frame • independent of blackout", "Letzter Empfang • unabhängig vom Blackout")));
        mon->addWidget(selected);
        mon->addWidget(monitor);
        auto diag = page(t("Diagnostics", "Diagnose"));
        diagnostics->setReadOnly(true);
        diag->addWidget(button(t("SDK check + open device (no frame writes)",
                                 "SDK prüfen und Gerät öffnen (keine Frames schreiben)"),
                               [this] { diagnose(true); }));
        diag->addWidget(diagnostics, 1);
        diag->addWidget(checks);
        diag->addWidget(label(t("✓ = backend accepted test data. Verify DMX separately.",
                                "✓ = Backend hat Testdaten angenommen. DMX separat messen.")));
        diag->addWidget(button(t("Export report", "Bericht exportieren"), [this] {
            auto path = QFileDialog::getSaveFileName(this, "JSON", "diagnostics.json");
            if (path.isEmpty())
                return;
            Obj o = last;
            o["sdk"] = diagnostics->toPlainText();
            o["running"] = engine.state() == QProcess::Running;
            o["exported"] = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
            o["logs"] = logs->toPlainText();
            o["physicalDMX"] = "unconfirmed";
            QSaveFile f(path);
            if (!f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(o).toJson()) < 0 || !f.commit())
                log(f.errorString());
        }));
        auto testPort = new QComboBox;
        testPort->addItems({"OUT 1", "OUT 2"});
        auto slider = new QSlider(Qt::Horizontal);
        slider->setRange(0, 255);
        connect(slider, &QSlider::valueChanged, value, &QSpinBox::setValue);
        connect(value, &QSpinBox::valueChanged, slider, &QSlider::setValue);
        auto tests = new QFormLayout;
        diag->addLayout(tests);
        tests->addRow("DMX", testPort);
        tests->addRow(t("Channel", "Kanal"), channel);
        tests->addRow(t("Value", "Wert"), value);
        tests->addRow(slider);
        seconds->setValue(5);
        tests->addRow(t("Duration (s)", "Dauer (s)"), seconds);
        auto applyTest = [this, testPort] {
            if (!last["online"].toBool() || engine.state() != QProcess::Running) {
                diagnostics->appendPlainText(t("Start the bridge first.", "Zuerst die Bridge starten."));
                return;
            }
            if (QMessageBox::question(this, "DMX",
                                      t("Apply test frame? Unset channels are zero. Other output stays live. "
                                        "Normal output resumes after timeout.",
                                        "Testframe anwenden? Unbelegte Kanäle sind null. Der andere Ausgang "
                                        "bleibt live. Nach Ablauf gilt wieder der normale Betrieb."),
                                      QMessageBox::Yes | QMessageBox::No,
                                      QMessageBox::No) == QMessageBox::Yes)
                command({{"test", testPort->currentIndex()},
                         {"channel", channel->value()},
                         {"value", value->value()},
                         {"seconds", seconds->value()}});
        };
        diag->addWidget(
            button(t("Test both outputs at zero", "Beide Ausgänge mit Nullwerten testen"), [this] {
                if (engine.state() == QProcess::Running &&
                    QMessageBox::question(this, "DMX",
                                          t("Send 512 zeros to BOTH outputs for the selected duration? Zero "
                                            "can trigger movement.",
                                            "512 Nullwerte für die gewählte Dauer an BEIDE Ausgänge senden? "
                                            "Null kann Bewegungen auslösen."),
                                          QMessageBox::Yes | QMessageBox::No,
                                          QMessageBox::No) == QMessageBox::Yes)
                    command({{"zeroBoth", seconds->value()}});
            }));
        diag->addWidget(button(t("Apply test", "Test anwenden"), applyTest));
        diag->addWidget(button(t("Zero channel", "Kanal nullen"), [=, this] {
            value->setValue(0);
            applyTest();
        }));
        diag->addWidget(button(t("End tests and clear test values", "Tests beenden und Testwerte löschen"),
                               [this] { command({{"reset", true}}); }));
        auto settings = page(t("Settings", "Einstellungen"));
        auto form = new QFormLayout;
        settings->addLayout(form);
        loss->addItem(t("Hold last frame", "Letzten Frame halten"), "hold");
        loss->addItem("Blackout", "blackout");
        loss->addItem(t("Fade to black", "Ausblenden"), "fade");
        loss->addItem(t("Scene from JSON", "Szene aus JSON"), "scene");
        form->addRow("FPS", fps);
        guardTime->setSingleStep(500);
        form->addRow("USB Watchdog (ms)", guardTime);
        settings->addWidget(
            label(t("A timeout stops the engine. Check the rig before restarting.",
                    "Bei Zeitüberschreitung stoppt die Engine. Vor dem Neustart Anlage prüfen.")));
        form->addRow(t("Signal loss", "Signalausfall"), loss);
        form->addRow("Timeout (ms)", timeout);
        form->addRow("Fade (ms)", fade);
        auto dark = new QCheckBox(t("Dark mode", "Dunkler Modus"));
        dark->setChecked(prefs.value("dark", true).toBool());
        connect(dark, &QCheckBox::toggled, this, &Window::theme);
        settings->addWidget(dark);
        auto language = new QComboBox;
        language->addItems({"English", "Deutsch"});
        language->setCurrentIndex(de);
        connect(language, &QComboBox::currentIndexChanged, this,
                [this](int i) { prefs.setValue("de", bool(i)); });
        form->addRow("Language (restart)", language);
#ifdef Q_OS_WIN
        auto autostart = new QCheckBox(t("Open dashboard at sign-in", "Dashboard bei Anmeldung öffnen"));
        QString key = "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run";
        autostart->setChecked(QSettings(key, QSettings::NativeFormat).contains("OpenDMXBridge"));
        connect(autostart, &QCheckBox::toggled, this, [key](bool on) {
            QSettings reg(key, QSettings::NativeFormat);
            if (on)
                reg.setValue("OpenDMXBridge",
                             "\"" + QDir::toNativeSeparators(QCoreApplication::applicationFilePath()) + "\"");
            else
                reg.remove("OpenDMXBridge");
        });
        settings->addWidget(autostart);
#endif
        settings->addWidget(label(root + "/config.json"));
        settings->addWidget(
            button(t("Save • restart bridge to apply", "Speichern • Bridge zum Anwenden neu starten"),
                   [this] { save(); }));
        settings->addStretch();
        addBackup();
        logs->setReadOnly(true);
        logs->setMaximumBlockCount(400);
        page("Logs")->addWidget(logs);
        auto about = page(t("About", "Info"));
        about->addWidget(label(
            "OpenDMXBridge   0.2.0   /   MIT\nArt-Net™ Designed by and Copyright Artistic Licence\nQt " +
            QString(qVersion()) + "   /   LGPLv3\n" +
            t("Update counters are software calls, not physical DMX measurements.",
              "Update-Zähler erfassen Softwareaufrufe. Physische DMX-Frequenz unbekannt.")));
        about->addStretch();
        connect(nav, &QListWidget::currentRowChanged, this, [this](int i) {
            pages->setCurrentIndex(i);
            title->setText(nav->item(i)->text());
        });
        nav->setCurrentRow(0);
        connect(start, &QPushButton::clicked, this, &Window::toggle);
        connect(blackout, &QPushButton::clicked, this, [this](bool on) { command({{"blackout", on}}); });
        connect(&engine, &QProcess::started, this, [this] {
            start->setText(t("Stop", "Stopp"));
            blackout->setEnabled(true);
            backend->setEnabled(false);
            performance->reset();
            showLock->setEnabled(true);
            setupMock->setEnabled(false);
            restoreButton->setEnabled(false);
            rollback->setEnabled(false);
            period.start();
            clock.start(100);
        });
        connect(&engine, &QProcess::finished, this, [this](int code) {
            idle();
            log("Exit " + QString::number(code));
            if (code == 6) {
                state->setText(t("USB watchdog stopped the engine. Check the interface before restarting.",
                                 "USB-Watchdog hat die Engine gestoppt. Vor Neustart Interface prüfen."));
                log(state->text());
                start->setText(t("Restart", "Neustart"));
            }
        });
        connect(&engine, &QProcess::errorOccurred, this, [this] {
            state->setText(engine.errorString());
            log(engine.errorString());
        });
        connect(&engine, &QProcess::readyReadStandardError, this, [this] {
            QString msg = QString::fromUtf8(engine.readAllStandardError());
            log(msg);
            QMessageBox::warning(this, "Bridge", msg);
        });
        connect(&clock, &QTimer::timeout, this, [this] {
            if (!pending) {
                pending = true;
                watchdog.start();
                command({});
            } else if (watchdog.elapsed() > 2000)
                state->setText(t("No response", "Keine Antwort"));
        });
        connect(&engine, &QProcess::readyReadStandardOutput, this, [this] {
            while (engine.canReadLine())
                updateState(QJsonDocument::fromJson(engine.readLine()).object());
        });
        probe.setProcessChannelMode(QProcess::MergedChannels);
        connect(&probe, &QProcess::readyReadStandardOutput, this,
                [this] { diagnostics->appendPlainText(QString::fromUtf8(probe.readAllStandardOutput())); });
        connect(&probe, &QProcess::errorOccurred, this,
                [this] { diagnostics->appendPlainText(probe.errorString()); });
        connect(&probe, &QProcess::finished, this, [this](int code) {
            if (code == 6)
                diagnostics->appendPlainText("USB watchdog timeout");
        });
        readConfig();
        theme(dark->isChecked());
        idle();
        if (QSystemTrayIcon::isSystemTrayAvailable()) {
            tray.setIcon(windowIcon());
            tray.setToolTip("OpenDMXBridge");
            connect(&tray, &QSystemTrayIcon::activated, this, [this](auto) {
                showNormal();
                raise();
                activateWindow();
            });
            tray.show();
        }
        if (qApp->arguments().contains("--smoke")) {
#ifdef DESKTOP_ACCEPTANCE
            if (qApp->arguments().contains("--verify-tools")) {
                QTimer::singleShot(0, this, [this] { verifyTools(); });
                return;
            }
#endif
            backend->setCurrentIndex(0);
            ip->setCurrentText("127.0.0.1");
            port->setValue(36458);
            toggle();
            auto check = new QTimer(this);
            connect(check, &QTimer::timeout, this, [this, check, ticks = 0, ready = 0]() mutable {
                ++ticks;
                bool ok = last["online"].toBool() && last["mock"].toBool() &&
                          last["network"].toString().startsWith("UDP ");
                ready = ok ? ready + 1 : 0;
                if (ready < 20 && ticks < 150)
                    return;
                check->stop();
                ok = ok && grab().save(root + "/smoke.png");
                close();
                qApp->exit(ok ? 0 : 1);
            });
            check->start(100);
        }
    }
};
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setOrganizationName("OpenDMXBridge");
    app.setApplicationName(app.arguments().contains("--smoke") ? "BridgeSmoke" : "BridgeDesktop");
    app.setStyle("Fusion");
    try {
        Window w;
        w.show();
        return app.exec();
    } catch (const std::exception &e) {
        QMessageBox::critical(nullptr, "OpenDMXBridge", e.what());
        return 2;
    }
}
