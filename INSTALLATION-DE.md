# Einrichtung unter Windows 10 und 11 x64

## Ohne Interface

1. ZIP vollständig entpacken und **BridgeDesktop.exe** öffnen. Im lokalen Projekt gibt es zusätzlich eine vorbereitete Ausgabe im Ordner dist/Lokal. Das Terminalprogramm OpenDMXBridge.exe muss neben der Oberfläche bleiben.
2. Unter Hardware **Mock / Simulation** wählen. Im Bereich Netzwerk 127.0.0.1 und UDP 6454 einstellen. Unter Zuordnung beide Ausgänge aktivieren, 0 und 1 eintragen und anwenden. Start drücken.
3. In Amadeus unter File → New Set → DMX Output die Option Node address und Art-Net wählen. 127.0.0.1 als Ziel verwenden. Dem Node zwei Universen zuordnen und jeweils einen Kanal belegen. Falls die tatsächlichen Port-Adressen 1 und 2 sind, die Zuordnung in der Bridge entsprechend ändern. Die Anzeigenummer im Pult kann von der gesendeten Adresse abweichen.
4. Auf dem Dashboard die RX-Zähler prüfen. Im DMX Monitor sieht man die zuletzt empfangenen Werte. Mit dem Mauszeiger über eine Zelle fahren, um Kanal und Wert zu lesen. Der Test mit dem originalen Amadeus-Sendemodul hat lokal funktioniert. Die komplette Amadeus-App wurde nicht bedient.

Bei einem zweiten Rechner die IPv4-Adresse des Bridge-PCs als Ziel eintragen. Im isolierten Lichtnetz für ältere Broadcast-Sender auf 0.0.0.0 lauschen. Nur vertrauenswürdige Absender in der Firewall zulassen. Bei Fehler 10048 eine zweite Bridge oder einen anderen Empfänger beenden.

## Später mit Eurolite

* In der lokalen Ausgabe dist/Lokal liegt das SDK bereits separat unter sdk. Beim portablen ZIP das [Chromateq USB SDK](https://www.chromateq.com/sdk/) herunterladen. Das Windows-Archiv 2026.11.12 entpacken. Sämtliche DLLs aus lib in den Unterordner sdk neben OpenDMXBridge.exe kopieren. Keine Qt-Dateien im Hauptordner überschreiben.
* Scheinwerfer zunächst trennen. Nur das Eurolite anschließen und im Geräte-Manager unter Eigenschaften → Details → Hardware-IDs die Kennung und den Treiber notieren. Die SDK-Dokumentation nennt VID 0483 und PID A1DF. Ob dein Gerät diese Kennung hat, ist offen. Bei Abweichungen vor einer Treiberänderung den Hersteller fragen. Bei passender Kennung und fehlendem Treiber den signierten Herstellerinstaller Driver/usb dmx drivers.exe nach Prüfung entsprechend dem SDK-Handbuch manuell als Administrator ausführen. Bestehende Treiber sichern.
* Andere Lichtprogramme schließen. Bridge stoppen. Unter Hardware Geräte auflisten, unter Diagnose die SDK-Prüfung starten. Das Öffnen kann die Ports auf Ausgabe schalten. Den JSON-Bericht exportieren. Bei zwei bestätigten Ausgangsports unter Hardware Chromateq USB und Geräteindex 0 wählen.
* Nur mit vorbereitetem Messgerät und ohne eingehende Showdaten starten. Den Test mit einem sicheren Wert auf Kanal 1 und 512 je Ausgang einzeln bestätigen. Die Gegenleitung beobachten. Bei sicheren Nullwerten zusätzlich den gemeinsamen Nulltest durchführen. Dann zwei unterschiedliche konstante Werte aus Amadeus auf beiden Leitungen messen. Empfangsausfall, USB-Abziehen, Neustart und Wiederkehr der Signale kontrolliert prüfen.

**Achtung** Nullwerte können etwa bei beweglichen Geräten eine Bewegung auslösen. Ein Test überschreibt den gesamten gewählten Ausgang. Unbelegte Testkanäle beginnen bei null. Nach Ablauf gilt wieder der normale Betrieb. Ein Stopp beendet die Verbindung ohne garantierten Blackout. Die Software hat keine unabhängige Sicherheitsabschaltung. Hardware und Scheinwerfer können Werte halten. Die Diagnose bestätigt höchstens die Annahme durch das Backend.

Einstellungen werden beim Start und Schließen gespeichert. Änderungen am Netzwerk oder an Ausfallwerten erfordern Stopp und erneuten Start. Beim Minimieren erscheint die Anwendung im Infobereich, sofern vorhanden. Die optionale Windows-Anmeldung öffnet nur das Dashboard.
