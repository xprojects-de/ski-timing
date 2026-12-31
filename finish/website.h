const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="de">
<head>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <meta charset="UTF-8">
    <title>Ski Timing</title>
    <style>
        /* No external fonts or files: the page is served on the slope without internet. */
        * { box-sizing: border-box; }
        body { margin: 0; background: #eef2f6; color: #0f172a; font-family: -apple-system, "Segoe UI", Roboto, Helvetica, Arial, sans-serif; -webkit-text-size-adjust: 100%; }
        header { background: #0f172a; color: #fff; }
        .bar { display: flex; align-items: center; justify-content: space-between; }
        .wrap { max-width: 560px; margin: 0 auto; padding: 0 14px; }
        header .wrap { padding-top: 14px; padding-bottom: 14px; }
        h1 { margin: 0; font-size: 1.15rem; letter-spacing: .01em; }
        h1 span { display: block; margin-top: 2px; font-size: .75rem; font-weight: 400; color: #94a3b8; }
        .link { display: flex; align-items: center; gap: 7px; font-size: .8rem; color: #cbd5e1; }
        .dot { width: 9px; height: 9px; border-radius: 50%; background: #64748b; }
        .dot.on { background: #22c55e; }
        .dot.off { background: #ef4444; }

        .card { margin: 14px 0; background: #fff; border: 1px solid #dbe2ea; border-radius: 12px; overflow: hidden; }
        .card > .bar { padding: 12px 14px; border-bottom: 1px solid #e8edf2; }
        h2 { margin: 0; font-size: .78rem; text-transform: uppercase; letter-spacing: .07em; color: #475569; }
        .badge { min-width: 26px; padding: 2px 9px; border-radius: 99px; background: #e8edf2; color: #334155; font-size: .8rem; font-weight: 600; text-align: center; }
        .csv { margin-left: 10px; color: #1d4ed8; font-size: .85rem; font-weight: 600; text-decoration: none; }

        .row { display: flex; align-items: baseline; justify-content: space-between; padding: 11px 14px; border-bottom: 1px solid #eef2f6; }
        .row:last-child { border-bottom: none; }
        .row .name { color: #475569; }
        .time { font-weight: 700; font-variant-numeric: tabular-nums; }
        .time small { margin-left: 3px; font-size: .8rem; font-weight: 500; color: #64748b; }
        #running .time { font-size: 1.6rem; }
        #running .row:first-child { background: #eff6ff; }
        #running .row:first-child .name { color: #1d4ed8; font-weight: 600; }
        /* About 8 rows, then the list scrolls inside the card so the page stays short with 100 times. */
        #results { max-height: 23rem; overflow-y: auto; -webkit-overflow-scrolling: touch; }
        #results .row:first-child .time { color: #15803d; font-size: 1.6rem; }
        .empty { padding: 18px 14px; color: #64748b; text-align: center; }
        .foot { padding: 12px 14px; border-top: 1px solid #e8edf2; }

        /* Buttons are tall: the page is used outdoors with cold fingers or gloves. */
        .btn { display: block; width: 100%; min-height: 60px; padding: 12px 14px; border: 1px solid #cbd5e1; border-radius: 9px; background: #fff; color: #0f172a; font: inherit; font-size: 1.05rem; font-weight: 600; cursor: pointer; }
        .btn + .btn { margin-top: 14px; }
        .btn:active { background: #f1f5f9; }
        .btn:disabled { opacity: .5; cursor: not-allowed; }
        .btn-danger { border-color: #fca5a5; color: #b91c1c; }
        .btn-danger:active { background: #fef2f2; }

        .overlay { position: fixed; top: 0; right: 0; bottom: 0; left: 0; display: flex; align-items: flex-end; justify-content: center; background: rgba(15, 23, 42, .55); }
        [hidden] { display: none !important; }
        .sheet { width: 100%; max-width: 560px; padding: 22px 16px 26px; background: #fff; border-radius: 16px 16px 0 0; }
        .sheet p { margin: 0 0 20px; font-size: 1.1rem; line-height: 1.4; white-space: pre-line; }
        .sheet .btn { min-height: 72px; font-size: 1.2rem; }
        .sheet .btn-danger { background: #dc2626; border-color: #dc2626; color: #fff; }
    </style>
</head>
<body>
    <header>
        <div class="wrap bar">
            <h1>Ski Timing<span>Ziel &middot; Modus <b id="mode">&ndash;</b></span></h1>
            <div class="link"><span class="dot" id="linkDot"></span><span id="linkText">Verbinde &hellip;</span></div>
        </div>
    </header>

    <div class="wrap">
        <section class="card">
            <div class="bar"><h2>Auf der Strecke</h2><span class="badge" id="runningCount">0</span></div>
            <div id="running"></div>
            <div class="foot">
                <button class="btn btn-danger" id="discardBtn" onclick="discardStarter()">Sturz: ältesten Läufer entfernen</button>
            </div>
        </section>

        <section class="card">
            <div class="bar">
                <h2>Ergebnisse</h2>
                <div><span class="badge" id="resultCount">0</span><a class="csv" href="/data" download="times.csv">CSV</a></div>
            </div>
            <div id="results"></div>
        </section>

        <section class="card">
            <div class="bar"><h2>Verwaltung</h2></div>
            <div class="foot" style="border-top: none">
                <button class="btn" id="modeBtn" onclick="toggleMode()">Modus wechseln</button>
                <button class="btn btn-danger" id="resetBtn" onclick="resetAll()">Alle Zeiten löschen</button>
            </div>
        </section>
    </div>

    <div class="overlay" id="dialog" hidden>
        <div class="sheet">
            <p id="dialogText"></p>
            <button class="btn btn-danger" id="dialogOk"></button>
            <button class="btn" id="dialogCancel" onclick="closeDialog()">Abbrechen</button>
        </div>
    </div>

    <script>
        let isUpdating = false;
        let isContinuous = false;  // Spiegelt den aktuellen Modus des Geräts
        let isLiveUpdating = false;
        let shownCsv = null;  // CSV text the results list was built from
        let dialogOpenedAt = 0;
        let lastCount = -1;  // number of stored times of the last /live answer, -1 = none yet

        // Own dialog instead of confirm() and alert(): the browser's buttons are too small for cold fingers.
        function ask(text, okLabel, onOk) {
          const ok = document.getElementById('dialogOk');
          ok.textContent = okLabel;
          ok.hidden = false;
          ok.onclick = () => { if (closeDialog()) onOk(); };
          dialogOpenedAt = Date.now();
          document.getElementById('dialogCancel').textContent = 'Abbrechen';
          document.getElementById('dialogText').textContent = text;
          document.getElementById('dialog').hidden = false;
        }

        // A message with a single button
        function notify(text) {
          document.getElementById('dialogOk').hidden = true;
          document.getElementById('dialogCancel').textContent = 'OK';
          document.getElementById('dialogText').textContent = text;
          document.getElementById('dialog').hidden = false;
          dialogOpenedAt = Date.now();
        }

        // The dialog opens under the finger: the second tap of a double tap must not answer it unread.
        // Returns whether it closed.
        function closeDialog() {
          if (Date.now() - dialogOpenedAt < 500) return false;
          document.getElementById('dialog').hidden = true;
          return true;
        }

        function applyModeButton(continuous) {
          isContinuous = continuous;
          document.getElementById('mode').textContent = continuous ? 'Continuous' : 'Normal';
          document.getElementById('modeBtn').textContent = continuous ? 'Auf Modus Normal wechseln' : 'Auf Modus Continuous wechseln';
        }

        // Shows whether the last /live poll reached the device, so a frozen page is not mistaken for a quiet course.
        function showLink(connected) {
          document.getElementById('linkDot').className = connected ? 'dot on' : 'dot off';
          document.getElementById('linkText').textContent = connected ? 'Verbunden' : 'Keine Verbindung';
        }

        function fetchStatus() {
          fetch('/status')
            .then(r => r.text())
            .then(mode => applyModeButton(mode.trim() === 'continuous'))
            .catch(err => console.error("Status-Fehler:", err));
        }

        function toggleMode() {
          const toContinuous = !isContinuous;
          const target = toContinuous ? "Continuous" : "Normal";
          ask("Modus auf " + target + " wechseln?\n\nDabei werden ALLE gespeicherten Zeiten und die Queue gelöscht!", "Modus wechseln", () => switchMode(toContinuous));
        }

        // The mode named in the dialog, not the one known now: the status poll keeps running while the dialog is open.
        function switchMode(toContinuous) {
          const btn = document.getElementById('modeBtn');
          btn.disabled = true;
          const endpoint = toContinuous ? '/enableContinuousMode' : '/disableContinuousMode';
          fetch(endpoint)
            .then(response => {
              if (response.ok) {
                applyModeButton(toContinuous);
              } else {
                notify("Fehler beim Moduswechsel!");
              }
            })
            .catch(err => {
              console.error("Netzwerkfehler:", err);
              notify("Verbindung zum Zeitmessgerät verloren!");
            })
            .finally(() => { btn.disabled = false; });
        }

        // The device calculates the running times, the page only shows them.
        function showRunning(times) {
          let html = "";

          if (times.length === 0) {
            html = "<div class='empty'>Kein Läufer auf der Strecke</div>";
          }

          times.forEach((ms, i) => {
            const name = i === 0 ? "Nächster im Ziel" : "Läufer " + (i + 1);
            html += "<div class='row'><span class='name'>" + name + "</span><span class='time'>" + (ms / 1000).toFixed(1) + "<small>s</small></span></div>";
          });

          document.getElementById('running').innerHTML = html;
          document.getElementById('runningCount').textContent = times.length;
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
              showLink(true);

              // Only a shortcut so a new time shows at once: the results are reloaded by their own timer anyway
              if (!isNaN(count) && count !== lastCount) {
                lastCount = count;
                updateTable();
              }
            })
            .catch(err => {
              console.error("Live-Fehler:", err);
              showLink(false);
            })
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
              // Rebuilding jumps back to the newest time, so leave the list alone while nothing changed
              if (csv === shownCsv) return;
              shownCsv = csv;

              let lines = csv.trim().split('\n').filter(line => line.length > 0);
              
              let tableHTML = "";
              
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

                  tableHTML += "<div class='row'><span class='name'>Nr. " + runNumber + "</span><span class='time'>" + formattedTime + "<small>s</small></span></div>";
                } else {
                  // Fallback für altes Format (nur Zeit)
                  let floatTime = parseFloat(line);
                  floatTime = floatTime / 1000.0;
                  let formattedTime = isNaN(floatTime) ? line : floatTime.toFixed(2);
                  let runNumber = i + 1;

                  tableHTML += "<div class='row'><span class='name'>Nr. " + runNumber + "</span><span class='time'>" + formattedTime + "<small>s</small></span></div>";
                }
              }
              
              if (lines.length === 0) {
                tableHTML = "<div class='empty'>Noch keine Zeiten</div>";
              }

              const results = document.getElementById('results');
              results.innerHTML = tableHTML;
              results.scrollTop = 0;  // a new time must be seen at once, wherever the list was scrolled to
              document.getElementById('resultCount').textContent = lines.length;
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

        function discardStarter() {
          ask("Ältesten Läufer entfernen?\n(z.B. wegen Sturz oder Fehlstart)\n\nDas kann nicht rückgängig gemacht werden!", "Läufer entfernen", discardOldest);
        }

        function discardOldest() {
          const btn = document.getElementById('discardBtn');
          btn.disabled = true;
          fetch('/discard')
            .then(response => {
              if (response.ok) {
                updateLive();
              } else {
                response.text().then(msg => notify("Fehler: " + msg));
              }
            })
            .catch(err => {
              console.error("Netzwerkfehler:", err);
              notify("Verbindung zum Zeitmessgerät verloren!");
            })
            .finally(() => {
              btn.disabled = false;
            });
        }

        function resetAll() {
          ask("Wirklich ALLE gespeicherten Zeiten und die Queue löschen?\n\nDas kann nicht rückgängig gemacht werden!", "Alles löschen", deleteAll);
        }

        function deleteAll() {
          const btn = document.getElementById('resetBtn');
          btn.disabled = true;
          fetch('/reset')
            .then(response => {
              if (response.ok) {
                updateTable();
                updateLive();
              } else {
                notify("Fehler beim Reset!");
              }
            })
            .catch(err => {
              console.error("Netzwerkfehler:", err);
              notify("Verbindung zum Zeitmessgerät verloren!");
            })
            .finally(() => {
              btn.disabled = false;
            });
        }
    </script>
</body>
</html>
)rawliteral";