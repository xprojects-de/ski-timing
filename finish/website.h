const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <meta charset="UTF-8">
    <style>
        body { font-family: Arial; text-align: center; margin: 0 auto; background-color: #f4f4f4; }
        h1 { color: #333; margin-top: 20px; }
        .tabelle { width: 95%; max-width: 600px; margin: 20px auto; border-collapse: collapse; background: white; box-shadow: 0 2px 5px rgba(0,0,0,0.1); }
        .tabelle td, .tabelle th { border: 1px solid #ddd; padding: 12px; font-size: 1.1em; }
        .tabelle th { background-color: #04AA6D; color: white; position: sticky; top: 0; }
        .tabelle tr:nth-child(even) { background-color: #f9f9f9; }
        .tabelle tr:hover { background-color: #f1f1f1; }
        .btn { padding: 12px 24px; font-size: 1.1em; margin: 15px auto; border: none; border-radius: 5px; cursor: pointer; display: block; width: 95%; max-width: 600px; }
        .btn-danger { background-color: #f44336; color: white; box-shadow: 0 2px 4px rgba(0,0,0,0.2); }
        .btn-danger:hover { background-color: #da190b; }
        .btn-danger:disabled { background-color: #aaa; cursor: not-allowed; }
        .btn-secondary { background-color: #555; color: white; box-shadow: 0 2px 4px rgba(0,0,0,0.2); }
        .btn-secondary:hover { background-color: #333; }
        .btn-secondary:disabled { background-color: #aaa; cursor: not-allowed; }
        .btn-mode-normal  { background-color: #2196F3; color: white; box-shadow: 0 2px 4px rgba(0,0,0,0.2); }
        .btn-mode-normal:hover  { background-color: #1565C0; }
        .btn-mode-continuous { background-color: #FF9800; color: white; box-shadow: 0 2px 4px rgba(0,0,0,0.2); }
        .btn-mode-continuous:hover { background-color: #E65100; }
        .btn-mode-normal:disabled, .btn-mode-continuous:disabled { background-color: #aaa; cursor: not-allowed; }
    </style>
</head>
<body>
    <h1>Ski Timing</h1>
    <button class="btn btn-danger" id="discardBtn" onclick="discardStarter()">⚠️ Sturz: Läufer aus Queue entfernen</button>
    <button class="btn btn-mode-normal" id="modeBtn" onclick="toggleMode()">🔄 Modus: Normal → Continuous</button>
    <button class="btn btn-secondary" id="resetBtn" onclick="resetAll()">🗑️ Alle Zeiten löschen (Reset)</button>
    <table class="tabelle" id="running">
        </table>
    <table class="tabelle" id="results">
        </table>

    <script>
        let isUpdating = false;
        let isContinuous = false;  // Spiegelt den aktuellen Modus des Geräts
        let isLiveUpdating = false;
        let lastCount = -1;  // number of stored times of the last /live answer, -1 = none yet

        function applyModeButton(continuous) {
          isContinuous = continuous;
          const btn = document.getElementById('modeBtn');
          if (continuous) {
            btn.className = 'btn btn-mode-continuous';
            btn.textContent = '🔄 Modus: Continuous → Normal';
          } else {
            btn.className = 'btn btn-mode-normal';
            btn.textContent = '🔄 Modus: Normal → Continuous';
          }
        }

        function fetchStatus() {
          fetch('/status')
            .then(r => r.text())
            .then(mode => applyModeButton(mode.trim() === 'continuous'))
            .catch(err => console.error("Status-Fehler:", err));
        }

        function toggleMode() {
          const target = isContinuous ? "Normal" : "Continuous";
          if (!confirm("Modus auf " + target + " wechseln?\n\nDabei werden ALLE gespeicherten Zeiten und die Queue gelöscht!")) return;
          const btn = document.getElementById('modeBtn');
          btn.disabled = true;
          const endpoint = isContinuous ? '/disableContinuousMode' : '/enableContinuousMode';
          fetch(endpoint)
            .then(response => {
              if (response.ok) {
                applyModeButton(!isContinuous);
              } else {
                alert("Fehler beim Moduswechsel!");
              }
            })
            .catch(err => {
              console.error("Netzwerkfehler:", err);
              alert("Verbindung zum Zeitmessgerät verloren!");
            })
            .finally(() => { btn.disabled = false; });
        }

        // The device calculates the running times, the page only shows them.
        function showRunning(times) {
          let tableHTML = "<thead><tr><th>Auf der Strecke</th><th>Laufzeit (s)</th></tr></thead><tbody>";

          if (times.length === 0) {
            tableHTML += "<tr><td colspan='2'>Kein Läufer auf der Strecke</td></tr>";
          }

          times.forEach((ms, i) => {
            tableHTML += "<tr><td>Läufer " + (i + 1) + "</td><td><strong>" + (ms / 1000).toFixed(1) + " s</strong></td></tr>";
          });

          tableHTML += "</tbody>";
          document.getElementById('running').innerHTML = tableHTML;
        }

        function updateLive() {
          // Polled every second: never stack requests when the WiFi is slow
          if (isLiveUpdating) return;
          isLiveUpdating = true;

          // Connecting alone was measured at up to 5.5 s on a weak link, so give up only after 10 s
          const controller = new AbortController();
          const timeoutId = setTimeout(() => controller.abort(), 10000);

          fetch('/live', { signal: controller.signal })
            .then(response => response.text())
            .then(text => {
              const lines = text.split('\n');
              const count = parseInt(lines[0]);
              const times = lines[1] ? lines[1].split(',').map(Number) : [];

              showRunning(times);

              // Only a shortcut so a new time shows at once: the results are reloaded by their own timer anyway
              if (!isNaN(count) && count !== lastCount) {
                lastCount = count;
                updateTable();
              }
            })
            .catch(err => console.error("Live-Fehler:", err))
            .finally(() => {
              clearTimeout(timeoutId);
              isLiveUpdating = false;
            });
        }

        function updateTable() {
          // Verhindere mehrfache parallele Requests
          if (isUpdating) {
            console.log("Update already in progress, skipping...");
            return;
          }

          isUpdating = true;

          // Timeout für fetch() - bricht Request nach 5 Sekunden ab
          const controller = new AbortController();
          const timeoutId = setTimeout(() => controller.abort(), 5000);

          fetch('/data', { signal: controller.signal })
            .then(response => {
              clearTimeout(timeoutId);
              return response.text();
            })
            .then(csv => {
              let lines = csv.trim().split('\n').filter(line => line.length > 0);
              
              let tableHTML = "<thead><tr><th>Nr.</th><th>Zeit (s)</th></tr></thead><tbody>";
              
              for (let i = lines.length - 1; i >= 0; i--) {
                let line = lines[i].trim();
                if (line === "") continue;

                // Parse CSV format: id,time
                let parts = line.split(',');
                if (parts.length >= 2) {
                  let runNumber = parts[0];
                  let floatTime = parseFloat(parts[1]);
                  floatTime = floatTime / 1000.0;
                  let formattedTime = isNaN(floatTime) ? parts[1] : floatTime.toFixed(2);

                  tableHTML += "<tr><td>" + runNumber + "</td><td><strong>" + formattedTime + " s</strong></td></tr>";
                } else {
                  // Fallback für altes Format (nur Zeit)
                  let floatTime = parseFloat(line);
                  floatTime = floatTime / 1000.0;
                  let formattedTime = isNaN(floatTime) ? line : floatTime.toFixed(2);
                  let runNumber = i + 1;

                  tableHTML += "<tr><td>" + runNumber + "</td><td><strong>" + formattedTime + " s</strong></td></tr>";
                }
              }
              
              tableHTML += "</tbody>";
              document.getElementById('results').innerHTML = tableHTML;
            })
            .catch(err => {
              if (err.name === 'AbortError') {
                console.error("Request timeout nach 5s");
              } else {
                console.error("Update Fehler:", err);
              }
            })
            .finally(() => {
              clearTimeout(timeoutId);
              isUpdating = false;
            });
        }

        // Auch den Modus: er kann am Gerät (4 s halten) oder von einem anderen Handy gewechselt werden
        setInterval(() => { updateTable(); fetchStatus(); }, 3000);
        setInterval(updateLive, 1000);
        updateTable();
        updateLive();
        fetchStatus();

        function discardStarter() {          if (!confirm("Älteste Startzeit verwerfen?\n(z.B. wegen Sturz oder Fehlstart)\n\nDiese Aktion kann nicht rückgängig gemacht werden!")) return;
          const btn = document.getElementById('discardBtn');
          btn.disabled = true;
          fetch('/discard')
            .then(response => {
              if (response.ok) {
                updateLive();
              } else {
                response.text().then(msg => alert("Fehler: " + msg));
              }
            })
            .catch(err => {
              console.error("Netzwerkfehler:", err);
              alert("Verbindung zum Zeitmessgerät verloren!");
            })
            .finally(() => {
              btn.disabled = false;
            });
        }

        function resetAll() {
          if (!confirm("Wirklich ALLE gespeicherten Zeiten und die Queue löschen?\n\nDiese Aktion kann nicht rückgängig gemacht werden!")) return;
          const btn = document.getElementById('resetBtn');
          btn.disabled = true;
          fetch('/reset')
            .then(response => {
              if (response.ok) {
                updateTable();
                updateLive();
              } else {
                alert("Fehler beim Reset!");
              }
            })
            .catch(err => {
              console.error("Netzwerkfehler:", err);
              alert("Verbindung zum Zeitmessgerät verloren!");
            })
            .finally(() => {
              btn.disabled = false;
            });
        }
    </script>
</body>
</html>
)rawliteral";