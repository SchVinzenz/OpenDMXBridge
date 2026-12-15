#pragma once
#include <QtWidgets>
#include <array>
#include <deque>

// Two series, auto-scaled independently of the other charts. -1 is unavailable.
class Trend final : public QWidget {
    std::deque<std::array<double, 2>> history;
    QString caption, unit;

  public:
    Trend(QString name, QString suffix) : caption(name), unit(suffix) {
        setMinimumSize(250, 128);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }
    void clear() {
        history.clear();
        update();
    }
    void add(std::array<double, 2> pair) {
        history.push_back(pair);
        if (history.size() > 60)
            history.pop_front();
        update();
    }
    int samples() const { return int(history.size()); }

  protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        bool dark = palette().color(QPalette::WindowText).lightness() > 127;
        p.setBrush(dark ? QColor("#1b2431") : QColor("#ffffff"));
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(rect(), 10, 10);
        auto fg = dark ? QColor("#e6edf6") : QColor("#162438");
        p.setPen(fg);
        p.drawText(14, 24, caption);
        double high = 1;
        for (auto pair : history)
            for (double v : pair)
                high = qMax(high, v);
        auto graph = QRectF(15, 65, width() - 30, height() - 90);
        auto font = p.font();
        font.setPixelSize(11);
        p.setFont(font);
        p.drawText(QRect(8, 5, width() - 22, 26), Qt::AlignRight | Qt::AlignVCenter,
                   "0 – " + QString::number(high, 'f', 1) + unit);
        p.drawText(QRect(14, height() - 22, width() - 28, 20), Qt::AlignRight | Qt::AlignVCenter,
                   QString("%1 / 60").arg(samples()));
        p.setFont(this->font());
        auto faint = fg;
        faint.setAlpha(42);
        p.setPen(faint);
        for (int i = 0; i < 5; i++) {
            double y = graph.bottom() - graph.height() * i / 4.;
            p.drawLine(QPointF(graph.left(), y), QPointF(graph.right(), y));
        }
        for (int i = 0; i < 2; ++i) {
            auto color = i == 0 ? (dark ? "#38d6b3" : "#007962") : (dark ? "#90baff" : "#355ca6");
            p.setPen(QPen(QColor(color), 2, i ? Qt::DashLine : Qt::SolidLine));
            double current = history.empty() ? -1 : history.back()[i];
            p.drawText(14 + i * (width() - 12) / 2, 47,
                       QString("%1   %2").arg(i + 1).arg(
                           current < 0 ? "—" : QString::number(current, 'f', 1) + unit));
            QPainterPath line;
            bool start = true;
            int k = 0;
            for (auto pair : history) {
                double x = graph.left() + graph.width() * k++ / std::max(1, samples() - 1);
                if (pair[i] < 0) {
                    start = true;
                    continue;
                }
                QPointF point(x, graph.bottom() - graph.height() * pair[i] / high);
                if (start) {
                    line.moveTo(point);
                    p.drawEllipse(point, 1.3, 1.3);
                    start = false;
                } else
                    line.lineTo(point);
            }
            p.drawPath(line);
        }
    }
};

class Performance final : public QWidget {
    std::array<Trend *, 5> graphs;
    std::array<QJsonObject, 2> previous{};
    QLabel *totals = new QLabel;
    bool de;

  public:
    explicit Performance(bool german) : de(german) {
        auto grid = new QGridLayout(this);
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setSpacing(12);
        graphs = {new Trend("ArtDmx  /  RX", " Hz"),
                  new Trend(de ? "Ausgabe  /  TX" : "Output  /  TX", " Hz"),
                  new Trend(de ? "Sequenzlücken" : "Sequence gaps", " /s"), new Trend("Jitter", " ms"),
                  new Trend(de ? "Latenz  /  RX → Ausgabe" : "Latency  /  RX → worker", " ms")};
        for (int i = 0; i < 5; ++i)
            grid->addWidget(graphs[i], i / 2, i % 2);
        totals->setWordWrap(true);
        grid->addWidget(totals, 2, 1);
        grid->addWidget(new QLabel(de ? "60 Messpunkte • ca. 1 s pro Punkt • 1 durchgezogen / 2 gestrichelt"
                                      : "60 samples • about 1 s each • 1 solid / 2 dashed"),
                        3, 0, 1, 2);
    }
    int samples() const { return graphs[0]->samples(); }
    void reset() {
        previous = {};
        totals->clear();
        for (auto g : graphs)
            g->clear();
    }
    void sample(const QJsonObject &s, qint64 ms) {
        std::array<std::array<double, 2>, 5> data{};
        QString details;
        for (int i = 0; i < 2; ++i) {
            auto b = s["outputs"].toArray().at(i).toObject();
            auto rate = [&](const char *key) {
                auto n = b[key].toInteger(), old = previous[i][key].toInteger();
                return n < old ? -1. : (n - old) * 1000. / ms;
            };
            auto age = b["age"].toInteger(-1);
            bool live = age >= 0 && age < s["timeout"].toInt();
            data[0][i] = rate("accepted");
            data[1][i] = rate("updates");
            data[2][i] = rate("missing");
            data[3][i] = live ? b["jitter"].toDouble(-1) : -1;
            data[4][i] = live ? b["latency"].toDouble(-1) : -1;
            details += QString(de ? "OUT %1   •   %2 Lücken   /   %3 verworfen\n"
                                  : "OUT %1   •   %2 gaps   /   %3 rejected\n")
                           .arg(i + 1)
                           .arg(b["missing"].toInteger())
                           .arg(b["dropped"].toInteger());
            previous[i] = b;
        }
        totals->setText(details + QString(de ? "\nBackend-Fehler   %1\nTX zählt Software-Updates."
                                             : "\nBackend errors   %1\nTX counts software updates.")
                                      .arg(s["usbErrors"].toInteger()));
        for (int j = 0; j < 5; ++j)
            graphs[j]->add(data[j]);
    }
};

class Sources final : public QTreeWidget {
    bool de;

  public:
    QList<int> proposal;
    bool conflict = false;
    explicit Sources(bool german) : de(german) {
        setRootIsDecorated(false);
        setSelectionMode(NoSelection);
        setUniformRowHeights(true);
        setHeaderLabels(
            {"IP", de ? "Universum" : "Universe", "RX", "Seq", "Slots", de ? "Alter" : "Age", "Status"});
        header()->setSectionResizeMode(QHeaderView::ResizeToContents);
        header()->setStretchLastSection(true);
    }
    void refresh(const QJsonObject &s) {
        auto src = s["sources"].toArray();
        QMap<int, int> active;
        for (auto item : src) {
            auto row = item.toObject();
            if (row["age"].toInteger() < 3000)
                active[row["address"].toInt()]++;
        }
        conflict = false;
        proposal = active.keys();
        int n = 0;
        for (auto item : src) {
            auto row = item.toObject();
            int a = row["address"].toInt();
            auto age = row["age"].toInteger();
            bool clash = age < 3000 && active.value(a) > 1;
            conflict |= clash;
            auto cell = n < topLevelItemCount() ? topLevelItem(n) : new QTreeWidgetItem(this);
            ++n;
            int k = 0;
            for (auto key : {"ip", "address", "count", "sequence", "slots"})
                cell->setText(k++, row[key].toVariant().toString());
            cell->setText(5, QString::number(age) + " ms");
            cell->setText(6, age >= 3000 ? (de ? "Inaktiv" : "Idle")
                             : clash     ? (de ? "Konflikt" : "Conflict")
                                         : "Live");
            cell->setForeground(6, clash ? QBrush(QColor("#e76265")) : QBrush());
        }
        while (topLevelItemCount() > n)
            delete takeTopLevelItem(n);
        if (conflict || proposal.size() > 2)
            proposal.clear();
    }
};
