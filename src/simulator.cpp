#include <QtWidgets>

class Lamps final : public QWidget {
  public:
    QJsonArray frames;
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const double w = width() / 4., h = height() / 2.;
        for (int u = 0; u < 2; ++u) {
            auto frame = frames.at(u).toArray();
            p.setPen(QColor("#9db2cb"));
            p.drawText(QRectF(8, h * u, width() - 16, 28), Qt::AlignVCenter,
                       QString("OUT %1     /     Amadeus U%1     →     Art-Net %2").arg(u + 1).arg(u));
            for (int j = 0; j < 4; ++j) {
                int channel = j == 3 ? 512 : j + 1;
                int v = frame.at(channel - 1).toInt();
                QPointF c(w * (j + .5), h * (u + .5));
                double r = qMin(w, h) * .225;
                QColor glow(255, 182, 89, v * 3 / 4);
                QRadialGradient g(c, r * 2.15);
                g.setColorAt(.32, glow);
                g.setColorAt(1, Qt::transparent);
                p.setPen(Qt::NoPen);
                p.setBrush(g);
                p.drawEllipse(c, r * 2.15, r * 2.15);
                p.setPen(QPen(QColor("#536174"), 3));
                p.setBrush(QColor("#10141a"));
                p.drawEllipse(c, r, r);
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(28 + v * 227 / 255, 34 + v * 193 / 255, 43 + v * 122 / 255));
                p.drawEllipse(c, r * .81, r * .81);
                p.setPen(v > 120 ? QColor("#372819") : QColor("#f5f7fb"));
                p.drawText(QRectF(c.x() - r, c.y() - r, r * 2, r * 2), Qt::AlignCenter, QString::number(v));
                p.setPen(QColor("#ced7e5"));
                p.drawText(QRectF(w * j, c.y() + r + 4, w, 26), Qt::AlignCenter,
                           QString("CH %1").arg(channel));
            }
        }
    }
};

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    QWidget window;
    window.setWindowTitle("OpenDMXBridge  |  Simulation 1024");
    window.setMinimumSize(680, 560);
    window.resize(810, 650);
    window.setStyleSheet(
        "QWidget{background:#101720;color:#ebeff7;font:14px 'Segoe UI';} QPushButton{padding:9px "
        "18px;background:#233248;border-radius:6px;} QPushButton:checked{background:#b23854;}");
    auto layout = new QVBoxLayout(&window);
    layout->setContentsMargins(25, 20, 25, 20);
    auto top = new QHBoxLayout;
    layout->addLayout(top);
    auto title = new QLabel("Simulation 1024   /   PAR 64");
    title->setStyleSheet("font: bold 22px 'Segoe UI';");
    top->addWidget(title, 1);
    auto blackout = new QPushButton("Blackout");
    blackout->setCheckable(true);
    top->addWidget(blackout);
    auto status = new QLabel("Starte lokalen Art-Net-Empfänger …");
    status->setStyleSheet("color:#51dfbf;");
    layout->addWidget(status);
    Lamps lamps;
    layout->addWidget(&lamps, 1);
    auto foot = new QLabel("Nur Simulation  •  Kein USB  •  Amadeus Set + Rig: opendmx-simulation");
    layout->addWidget(foot);
    QProcess bridge;
    QTimer timer;
    bool pending = false;
    auto command = [&](QJsonObject obj) {
        if (bridge.state() == QProcess::Running)
            bridge.write(QJsonDocument(obj).toJson(QJsonDocument::Compact) + "\n");
    };
    QObject::connect(&timer, &QTimer::timeout, [&] {
        if (!pending && bridge.state() == QProcess::Running) {
            command({});
            pending = true;
        }
    });
    QObject::connect(blackout, &QPushButton::clicked, [&](bool on) { command({{"blackout", on}}); });
    QObject::connect(&bridge, &QProcess::readyReadStandardOutput, [&] {
        while (bridge.canReadLine()) {
            pending = false;
            auto s = QJsonDocument::fromJson(bridge.readLine()).object();
            auto net = s["network"].toString();
            auto outputs = s["outputs"].toArray();
            if (!s["mock"].toBool() || !s["online"].toBool() || !net.startsWith("UDP ")) {
                status->setText(net + "   •   Bei Portkonflikt andere Bridge stoppen");
                continue;
            }
            auto activity = [&](int i) {
                auto b = outputs.at(i).toObject();
                auto age = b["age"].toInteger(-1);
                return QString("U%1   %2   %3 RX")
                    .arg(i + 1)
                    .arg(age < 0      ? "Wartet"
                         : age < 2000 ? "Live"
                                      : "Hold")
                    .arg(b["accepted"].toInteger());
            };
            status->setText(net + "    /    " + activity(0) + "    /    " + activity(1));
            lamps.frames = s["values"].toArray();
            lamps.update();
        }
    });
    QObject::connect(&bridge, &QProcess::errorOccurred, [&] { status->setText(bridge.errorString()); });
    QObject::connect(&bridge, &QProcess::finished, [&] { status->setText("Bridge beendet"); });
    QString exe = QCoreApplication::applicationDirPath() + "/OpenDMXBridge";
#ifdef Q_OS_WIN
    exe += ".exe";
#endif
    bridge.start(exe, {"--mock", "--control"});
    timer.start(50);
    window.show();
    int result = app.exec();
    timer.stop();
    command({{"stop", true}});
    bridge.closeWriteChannel();
    if (!bridge.waitForFinished(2000))
        bridge.kill();
    return result;
}
