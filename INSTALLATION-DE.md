# Einrichtung unter Windows 10 und 11 x64

## Neu in Version 0.2.0

1. Unter **Sicherung** die aktuelle Konfiguration exportieren. Beim Import im gestoppten Zustand prüft die Bridge die JSON-Datei und sichert den vorherigen Stand. Prüfe vor dem Start das gewählte Backend.
2. **Verbindungsassistent** öffnen. „Lokale Simulation starten“ speichert Mock, 127.0.0.1, Port 6454 und die Zuordnung 0/1. Vorher den separaten Simulator stoppen. Prüfe im Assistenten UDP, Backend, RX und TX.
3. Unter **Art-Net-Quellen** erscheinen auch unzugeordnete Universen. Einträge bleiben drei Sekunden aktiv. Bei ein oder zwei eindeutigen Universen „Vorschlag prüfen“ wählen, Ausgänge kontrollieren und „Zuordnung anwenden“ drücken. Bei konkurrierenden IPs oder mehr als zwei Universen erfolgt keine automatische Auswahl.
4. **Performance** zeigt bis zu 60 Messpunkte. RX zählt akzeptierte Pakete und TX erfolgreiche Software-Updates. Sequenzlücken sind ein Hinweis auf möglichen Paketverlust. Jitter misst die Schwankung der Ankunftsabstände. Die Latenz endet vor dem USB-Aufruf.
5. **Show-Modus** sperrt Konfigurationsänderungen, manuelle Tests, Stopp und Schließen. Blackout bleibt bedienbar. Zum Entsperren die Rückfrage bestätigen. Die Sperre verhindert keine fremden UDP-Pakete.
6. Unter Einstellungen den **USB-Watchdog** zwischen 1 und 60 Sekunden einstellen. Standard sind 5 Sekunden, beim Öffnen mindestens 15 Sekunden und bei der Diagnose mindestens 20 Sekunden. Bei einer Blockade endet der Ausgabeprozess mit Code 6. Erst Anlage prüfen und dann über Neustart die Ausgabe erneut freigeben. Hardware kann letzte Werte halten.

**BridgeSimulator.exe** zeigt je Ausgang die Kanäle 1, 2, 3 und 512 als PAR-Scheinwerfer an. Auf diesem PC passt dazu das Amadeus-Set und Rig „opendmx-simulation“. Der Simulator verwendet denselben Port wie die normale Bridge. Nur einen Empfänger gleichzeitig starten.

## Ohne Interface

1. ZIP vollständig entpacken und **BridgeDesktop.exe** öffnen. Im lokalen Projekt gibt es zusätzlich eine vorbereitete Ausgabe im Ordner dist/OpenDMXBridge-0.2.0-Lokal. Das Terminalprogramm OpenDMXBridge.exe muss neben der Oberfläche bleiben.
2. Unter Hardware **Mock / Simulation** wählen. Im Bereich Netzwerk 127.0.0.1 und UDP 6454 einstellen. Unter Zuordnung beide Ausgänge aktivieren, 0 und 1 eintragen und anwenden. Start drücken.
3. In Amadeus unter File → New Set → DMX Output die Option Node address und Art-Net wählen. 127.0.0.1 als Ziel verwenden. Dem Node zwei Universen zuordnen und jeweils einen Kanal belegen. Falls die tatsächlichen Port-Adressen 1 und 2 sind, die Zuordnung in der Bridge entsprechend ändern. Die Anzeigenummer im Pult kann von der gesendeten Adresse abweichen.
4. Auf dem Dashboard die RX-Zähler prüfen. Im DMX Monitor sieht man die zuletzt empfangenen Werte. Mit dem Mauszeiger über eine Zelle fahren, um Kanal und Wert zu lesen. Der Test mit dem originalen Amadeus-Sendemodul hat lokal funktioniert. Die komplette Amadeus-App wurde nicht bedient.

Bei einem zweiten Rechner die IPv4-Adresse des Bridge-PCs als Ziel eintragen. Im isolierten Lichtnetz für ältere Broadcast-Sender auf 0.0.0.0 lauschen. Nur vertrauenswürdige Absender in der Firewall zulassen. Bei Fehler 10048 eine zweite Bridge oder einen anderen Empfänger beenden.

## Später mit Eurolite

* In der lokalen Ausgabe dist/OpenDMXBridge-0.2.0-Lokal liegt das SDK bereits separat unter sdk. Beim portablen ZIP das [Chromateq USB SDK](https://www.chromateq.com/sdk/) herunterladen. Das Windows-Archiv 2026.11.12 entpacken. Sämtliche DLLs aus lib in den Unterordner sdk neben OpenDMXBridge.exe kopieren. Keine Qt-Dateien im Hauptordner überschreiben.
* Scheinwerfer zunächst trennen. Nur das Eurolite anschließen und im Geräte-Manager unter Eigenschaften → Details → Hardware-IDs die Kennung und den Treiber notieren. Die SDK-Dokumentation nennt VID 0483 und PID A1DF. Ob dein Gerät diese Kennung hat, ist offen. Bei Abweichungen vor einer Treiberänderung den Hersteller fragen. Bei passender Kennung und fehlendem Treiber den signierten Herstellerinstaller Driver/usb dmx drivers.exe nach Prüfung entsprechend dem SDK-Handbuch manuell als Administrator ausführen. Bestehende Treiber sichern.
* Andere Lichtprogramme schließen. Bridge stoppen. Unter Hardware Geräte auflisten, unter Diagnose die SDK-Prüfung starten. Das Öffnen kann die Ports auf Ausgabe schalten. Den JSON-Bericht exportieren. Bei zwei bestätigten Ausgangsports unter Hardware Chromateq USB und Geräteindex 0 wählen.
* Nur mit vorbereitetem Messgerät und ohne eingehende Showdaten starten. Den Test mit einem sicheren Wert auf Kanal 1 und 512 je Ausgang einzeln bestätigen. Die Gegenleitung beobachten. Bei sicheren Nullwerten zusätzlich den gemeinsamen Nulltest durchführen. Dann zwei unterschiedliche konstante Werte aus Amadeus auf beiden Leitungen messen. Empfangsausfall, USB-Abziehen, Neustart und Wiederkehr der Signale kontrolliert prüfen.

**Achtung** Nullwerte können etwa bei beweglichen Geräten eine Bewegung auslösen. Ein Test überschreibt den gesamten gewählten Ausgang. Unbelegte Testkanäle beginnen bei null. Nach Ablauf gilt wieder der normale Betrieb. Ein Stopp beendet die Verbindung ohne garantierten Blackout. Die Software hat keine unabhängige Sicherheitsabschaltung. Hardware und Scheinwerfer können Werte halten. Die Diagnose bestätigt höchstens die Annahme durch das Backend.

Einstellungen werden beim Start und Schließen gespeichert. Änderungen am Netzwerk oder an Ausfallwerten erfordern Stopp und erneuten Start. Beim Minimieren erscheint die Anwendung im Infobereich, sofern vorhanden. Die optionale Windows-Anmeldung öffnet nur das Dashboard.
