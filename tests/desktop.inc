// Runs in the dedicated smoke profile with a loopback-only mock engine.
void verifyTools() {
    auto require = [](bool pass, const char *stage) {
        if (!pass) {
            qCritical() << "Desktop acceptance failed:" << stage;
            std::_Exit(11);
        }
    };
    theme(false);
    Sources check(de);
    check.refresh({{"sources", Arr{Obj{{"address", 1}, {"ip", "127.0.0.1"}, {"age", 0}},
                                   Obj{{"address", 1}, {"ip", "127.0.0.2"}, {"age", 0}}}}});
    require(check.conflict && check.proposal.isEmpty(), "source conflict");
    check.refresh({{"sources", Arr{Obj{{"address", 1}, {"age", 0}}, Obj{{"address", 2}, {"age", 3000}}}}});
    require(!check.conflict && check.proposal == QList<int>{1}, "expiry");
    theme(true);
    backend->setCurrentIndex(0);
    ip->setCurrentText("127.0.0.1");
    port->setValue(36458);
    name->setText("OpenDMXBridge");
    guardTime->setValue(3500);
    timeout->setValue(2000);
    for (int i = 0; i < 2; ++i) {
        address[i]->setValue(i);
        enabled[i]->setChecked(true);
    }
    auto backup = root + "/acceptance.json";
    writeJson(backup, QJsonDocument(currentConfig()).toJson());
    guardTime->setValue(4000);
    restore(backup);
    require(guardTime->value() == 3500, "restore");
    restore(root + "/previous.json");
    require(guardTime->value() == 4000, "rollback");
    QFile malformed(root + "/broken.json");
    require(malformed.open(QIODevice::WriteOnly), "test config");
    malformed.write("{\"address\":[0,99999]}");
    malformed.close();
    bool rejected = false;
    try {
        restore(malformed.fileName());
    } catch (...) {
        rejected = true;
    }
    require(rejected && guardTime->value() == 4000, "invalid backup");
    nav->setCurrentRow(Assistant);
    setupMock->click();
    auto pulse = new QTimer(this);
    auto udp = new QUdpSocket(this);
    connect(pulse, &QTimer::timeout, this,
            [this, require, pulse, udp, ticks = 0, frames = 0, patched = false, blacked = false]() mutable {
                require(++ticks < 650, "timeout");
                if (!last["online"].toBool() || !last["mock"].toBool() ||
                    last["network"].toString() != "UDP 127.0.0.1:36458")
                    return;
                for (int i = 0; i < 2; ++i) {
                    if (i == 1 && frames % 9 == 8)
                        continue;
                    QByteArray d(530, 0);
                    d.replace(0, 8, QByteArray("Art-Net\0", 8));
                    d[9] = 80;
                    d[11] = 14;
                    d[12] = char(1 + frames % 255);
                    d[14] = char(21 + i);
                    d[16] = 2;
                    for (int k = 0; k < 512; ++k)
                        d[18 + k] = char((k * 11 + frames + 110 * i) % 256);
                    udp->writeDatagram(d, QHostAddress::LocalHost, 36458);
                }
                ++frames;
                auto capture = [&](Page page, QString file) {
                    nav->setCurrentRow(page);
                    require(grab().save(root + "/" + file + ".png"), "capture");
                };
                if (!patched && sources->proposal == QList<int>{21, 22}) {
                    require(sources->topLevelItemCount() == 2 && guide->text().contains("UDP"), "wizard");
                    capture(Senders, "sources");
                    suggest->click();
                    require(nav->currentRow() == Mapping && address[0]->value() == 21 &&
                                address[1]->value() == 22,
                            "proposal");
                    auto buttons = pages->widget(Mapping)->findChildren<QPushButton *>();
                    require(buttons.size() == 1, "mapping controls");
                    buttons.front()->click();
                    patched = true;
                }
                if (!patched || performance->samples() < 8)
                    return;
                if (!blacked) {
                    for (auto b : last["outputs"].toArray())
                        require(b.toObject()["updates"].toInt() > 0, "TX");
                    capture(Assistant, "guide");
                    capture(Perf, "performance");
                    showLock->click();
                    require(locked && !start->isEnabled() && !pages->widget(Mapping)->isEnabled() &&
                                !pages->widget(Diagnostics)->isEnabled() && !restoreButton->isEnabled() &&
                                blackout->isEnabled(),
                            "lock");
                    capture(Dash, "dashboard");
                    blackout->click();
                    blacked = true;
                    return;
                }
                if (!last["blackout"].toBool())
                    return;
                for (auto row : last["values"].toArray())
                    for (auto value : row.toArray())
                        if (value.toInt() != 0)
                            return;
                setLocked(false);
                require(start->isEnabled() && pages->widget(Mapping)->isEnabled(), "unlock");
                pulse->stop();
                close();
                qApp->exit(0);
            });
    pulse->start(25);
}
