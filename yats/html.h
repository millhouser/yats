const char* captivePortalPage = R"rawliteral(
<!DOCTYPE html>
<html lang="de">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>YATS - Uhrzeit einstellen</title>
    <link rel="stylesheet" href="/style.css?v=6">
</head>
<body>
    <div class="container">
        <main class="settings-card">
            <h1>YATS Access Point</h1>
            <p>Die Uhrzeit wird einmalig von der Uhr deines verbundenen Geräts übernommen.</p>
            <p id="timeSyncStatus" role="status">Uhrzeit wird übertragen ...</p>
            <nav class="page-actions">
                <a class="btn-primary" href="/dashboard">Zur Sensorübersicht</a>
            </nav>
        </main>
    </div>
    <script>
        fetch('/time', {
            method: 'POST',
            headers: {'Content-Type': 'application/json'},
            body: JSON.stringify({epochSeconds: Math.floor(Date.now() / 1000)})
        })
        .then(async response => {
            const result = await response.json();
            if (!response.ok || !result.success) {
                throw new Error(result.message || 'Zeitübernahme fehlgeschlagen');
            }
            document.getElementById('timeSyncStatus').textContent =
                'Uhrzeit erfolgreich übernommen.';
            setTimeout(() => window.location.replace('/dashboard'), 1000);
        })
        .catch(error => {
            document.getElementById('timeSyncStatus').textContent =
                'Uhrzeit konnte nicht übernommen werden: ' + error.message;
        });
    </script>
</body>
</html>
)rawliteral";

// start page
const char* startPage = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <title>yats</title>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <link rel="stylesheet" href="/style.css?v=6">
    <!--
    <style>
        body { font-family: Arial; margin: 40px; color: #FFFFFF; }
        button { padding: 10px 20px; margin: 5px; font-size: 16px; }
    </style>
    -->
</head>
<body>
    <div class="container">
        <header>
            <h1>🌡️ yats</h1>
            <p>Temperatur- und Luftfeuchtigkeitsmessung</p>
        </header>

        <main class="settings-card">
            <h2>Aktuelle Messwerte</h2>
            <div class="sensor-grid">
                <section class="sensor-reading">
                    <h3>Temperatur</h3>
                    <p class="sensor-value"><span id="current_temp">--.-</span><span> °C</span></p>
                </section>
                <section class="sensor-reading">
                    <h3>Luftfeuchtigkeit</h3>
                    <p class="sensor-value"><span id="current_humi">--.-</span><span> %</span></p>
                </section>
            </div>
            <p class="reading-time">Datum/Uhrzeit: <span id="current_datetime">--.--.-- --:--</span></p>

            <h2 class="history-heading">Verlauf (48 Stunden)</h2>
            <div class="chart-reading">
                <h3>Temperatur</h3>
                <canvas id="tempChart" role="img" aria-label="Temperaturverlauf"></canvas>
            </div>
            <div class="chart-reading">
                <h3>Luftfeuchtigkeit</h3>
                <canvas id="humiChart" role="img" aria-label="Verlauf der Luftfeuchtigkeit"></canvas>
            </div>

            <h2 class="history-heading">Minima und Maxima</h2>
            <div class="history-grid">
                <section class="history-reading">
                    <h3>Temperatur</h3>
                    <p>Minimum: <strong><span id="min_temp">--.-</span> °C</strong></p>
                    <p class="reading-time"><span id="min_temp_datetime">--.--.-- --:--</span></p>
                    <p>Maximum: <strong><span id="max_temp">--.-</span> °C</strong></p>
                    <p class="reading-time"><span id="max_temp_datetime">--.--.-- --:--</span></p>
                </section>
                <section class="history-reading">
                    <h3>Luftfeuchtigkeit</h3>
                    <p>Minimum: <strong><span id="min_humi">--.-</span> %</strong></p>
                    <p class="reading-time"><span id="min_humi_datetime">--.--.-- --:--</span></p>
                    <p>Maximum: <strong><span id="max_humi">--.-</span> %</strong></p>
                    <p class="reading-time"><span id="max_humi_datetime">--.--.-- --:--</span></p>
                </section>
            </div>

            <nav class="page-actions">
                <button class="btn-primary" onclick="refreshData()">🔄 Aktualisieren</button>
                <a class="btn-secondary" href="/history.json">📋 Verlauf als Rohdaten</a>
                <a class="btn-secondary" href="/settingspage">⚙️ Zu den Einstellungen</a>
            </nav>
        </main>
    </div>

    <script>
        function updateSensors() {
            fetch('/sensors').then(response => response.json())
                .then(data => {
                    document.getElementById('current_temp').innerText = data.current_temp;
                    document.getElementById('current_humi').innerText = data.current_humi;
                    document.getElementById('current_datetime').innerText = data.current_datetime;
                    document.getElementById('min_temp').innerText = data.min_temp;
                    document.getElementById('min_temp_datetime').innerText = data.min_temp_datetime;
                    document.getElementById('max_temp').innerText = data.max_temp;
                    document.getElementById('max_temp_datetime').innerText = data.max_temp_datetime;
                    document.getElementById('min_humi').innerText = data.min_humi;
                    document.getElementById('min_humi_datetime').innerText = data.min_humi_datetime;
                    document.getElementById('max_humi').innerText = data.max_humi;
                    document.getElementById('max_humi_datetime').innerText = data.max_humi_datetime;
                });
        }

        function updateHistory() {
            fetch('/history').then(response => response.json())
                .then(history => {
                    drawChart(document.getElementById('tempChart'), history.time, history.temp, '#667eea', '°C');
                    drawChart(document.getElementById('humiChart'), history.time, history.humi, '#764ba2', '%');
                });
        }

        function refreshData() {
            updateSensors();
            updateHistory();
        }

        function drawChart(canvas, times, values, color, unit) {
            const rect = canvas.getBoundingClientRect();
            const width = Math.max(280, Math.round(rect.width));
            const height = 220;
            const ratio = window.devicePixelRatio || 1;
            canvas.width = width * ratio;
            canvas.height = height * ratio;
            canvas.style.height = height + 'px';

            const ctx = canvas.getContext('2d');
            ctx.setTransform(ratio, 0, 0, ratio, 0, 0);
            ctx.clearRect(0, 0, width, height);

            const left = 48;
            const right = 12;
            const top = 12;
            const bottom = 32;
            const chartWidth = width - left - right;
            const chartHeight = height - top - bottom;

            if (!values.length) {
                ctx.fillStyle = '#777';
                ctx.font = '14px sans-serif';
                ctx.fillText('Noch keine Messwerte', left + 10, height / 2);
                return;
            }

            let min = Math.min(...values);
            let max = Math.max(...values);
            if (min === max) {
                min -= 1;
                max += 1;
            } else {
                const padding = (max - min) * 0.1;
                min -= padding;
                max += padding;
            }

            ctx.strokeStyle = '#e1e5e9';
            ctx.fillStyle = '#777';
            ctx.font = '11px sans-serif';
            ctx.lineWidth = 1;
            for (let i = 0; i <= 4; i++) {
                const y = top + chartHeight * i / 4;
                ctx.beginPath();
                ctx.moveTo(left, y);
                ctx.lineTo(width - right, y);
                ctx.stroke();
                const value = max - (max - min) * i / 4;
                ctx.fillText(value.toFixed(1) + unit, 4, y + 4);
            }

            ctx.strokeStyle = color;
            ctx.fillStyle = color;
            ctx.lineWidth = 2;
            ctx.beginPath();
            values.forEach((value, i) => {
                const x = values.length === 1
                    ? left + chartWidth / 2
                    : left + chartWidth * i / (values.length - 1);
                const y = top + chartHeight * (max - value) / (max - min);
                if (i === 0) ctx.moveTo(x, y);
                else ctx.lineTo(x, y);
            });
            ctx.stroke();

            ctx.fillStyle = '#777';
            ctx.textAlign = 'center';
            const labelCount = Math.min(5, times.length);
            for (let i = 0; i < labelCount; i++) {
                const dataIndex = labelCount === 1 ? 0 : Math.round(i * (times.length - 1) / (labelCount - 1));
                const x = times.length === 1
                    ? left + chartWidth / 2
                    : left + chartWidth * dataIndex / (times.length - 1);
                const date = new Date(times[dataIndex] * 1000);
                ctx.fillText(date.toLocaleTimeString([], {hour: '2-digit', minute: '2-digit'}), x, height - 8);
            }
        }
        
        // Status beim Laden der Seite aktualisieren
        refreshData();
        setInterval(updateSensors, 5000);
        setInterval(updateHistory, 60000);
        window.addEventListener('resize', updateSensors);
        window.addEventListener('resize', updateHistory);

    </script>
</body>
</html>
)rawliteral";

String settingsPage = R"rawliteral(
<!DOCTYPE html>
<html lang="de">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>yats - Einstellungen</title>
    <link rel="stylesheet" href="/style.css?v=6">
</head>
<body>
    <div class="container">
        <header>
            <h1>🔧 yats Konfiguration</h1>
            <p>Aktuelle IP: )rawliteral" + WiFi.localIP().toString() + R"rawliteral(</p>
        </header>

        <nav class="page-actions">
            <a class="btn-secondary" href="/dashboard">← Zurück zur Startseite</a>
        </nav>
        <!--AP_TIME_SYNC_LINK-->
        
        <div class="settings-card">
            <h2>Geräteeinstellungen</h2>
            <form id="settingsForm">
                <div class="form-group">
                    <label for="ssid">SSID:</label>
                    <input type="text" id="ssid" name="ssid" required>
                </div>
                
                <div class="form-group">
                    <label for="password">Passwort:</label>
                    <input type="password" id="password" name="password" required>
                </div>
                
                <div class="form-group">
                    <label for="ssidAP">SSID Access Point Mode:</label>
                    <input type="text" id="ssidAP" name="ssidAP" required>
                </div>

                <div class="form-group">
                    <label for="mqttServer">MQTT Broker (Host):</label>
                    <input type="text" id="mqttServer" name="mqttServer" placeholder="test.mosquitto.org">
                </div>

                <div class="form-group">
                    <label for="mqttPort">MQTT Port:</label>
                    <input type="number" id="mqttPort" name="mqttPort" value="1883">
                </div>

                <div class="form-group">
                    <label for="mqttTopic">MQTT Topic (root):</label>
                    <input type="text" id="mqttTopic" name="mqttTopic" value="yats">
                </div>

                <div class="form-group">
                    <label for="mqttUsername">MQTT Username:</label>
                    <input type="text" id="mqttUsername" name="mqttUsername" placeholder="optional">
                </div>

                <div class="form-group">
                    <label for="mqttPassword">MQTT Password:</label>
                    <input type="password" id="mqttPassword" name="mqttPassword" placeholder="optional">
                </div>

                <!--
                <div class="form-group">
                    <label for="refreshInterval">Aktualisierungsintervall (Sekunden):</label>
                    <input type="number" id="refreshInterval" name="refreshInterval" min="1" max="3600" required>
                </div>

                <div class="form-group">
                    <label class="checkbox-container">
                        <input type="checkbox" id="enableNotifications" name="enableNotifications">
                        <span class="checkmark"></span>
                        Benachrichtigungen aktivieren
                    </label>
                </div>
                
                <div class="form-group">
                    <label for="threshold">Schwellenwert:</label>
                    <input type="number" id="threshold" name="threshold" step="0.1" required>
                </div>
                
                <div class="form-group">
                    <label for="apiKey">API-Schlüssel:</label>
                    <input type="password" id="apiKey" name="apiKey" placeholder="Optional">
                </div>
                -->

                <button type="submit" class="btn-primary">💾 Speichern</button>
                <button type="button" class="btn-secondary" onclick="loadCurrentSettings()">🔄 Zurücksetzen</button>
            </form>
        </div>
        
        <div class="status-message" id="statusMessage"></div>
    </div>

    <script>
        // Aktuelle Einstellungen beim Laden der Seite abrufen
        window.onload = function() {
            loadCurrentSettings();
        };

        function loadCurrentSettings() {
            fetch('/settings')
                .then(response => response.json())
                .then(data => {
                    // document.getElementById('deviceName').value = data.deviceName;
                    // document.getElementById('refreshInterval').value = data.refreshInterval;
                    // document.getElementById('enableNotifications').checked = data.enableNotifications;
                    // document.getElementById('threshold').value = data.threshold;
                    // document.getElementById('apiKey').value = data.apiKey;
                    document.getElementById('ssid').value = data.ssid;
                    document.getElementById('password').value = data.password;
                    document.getElementById('ssidAP').value = data.ssidAP;
                    document.getElementById('mqttServer').value = data.mqttServer || '';
                    document.getElementById('mqttPort').value = data.mqttPort || 1883;
                    document.getElementById('mqttTopic').value = data.mqttTopic || '';
                    document.getElementById('mqttUsername').value = data.mqttUsername || '';
                    document.getElementById('mqttPassword').value = data.mqttPassword || '';
                })
                .catch(error => {
                    showStatus('Fehler beim Laden der Einstellungen: ' + error, 'error');
                });
        }

        document.getElementById('settingsForm').addEventListener('submit', function(e) {
            e.preventDefault();
            
            const formData = new FormData(e.target);
            const settings = {};
            
            // settings.deviceName = formData.get('deviceName');
            // settings.refreshInterval = parseInt(formData.get('refreshInterval'));
            // settings.enableNotifications = formData.has('enableNotifications');
            // settings.threshold = parseFloat(formData.get('threshold'));
            // settings.apiKey = formData.get('apiKey') || '';

            settings.ssid = formData.get('ssid');
            settings.password = formData.get('password');
            settings.ssidAP = formData.get('ssidAP');
            settings.mqttServer = formData.get('mqttServer') || '';
            settings.mqttPort = parseInt(formData.get('mqttPort')) || 1883;
            settings.mqttTopic = formData.get('mqttTopic') || '';
            settings.mqttUsername = formData.get('mqttUsername') || '';
            settings.mqttPassword = formData.get('mqttPassword') || '';

            fetch('/settings', {
                method: 'POST',
                headers: {
                    'Content-Type': 'application/json',
                },
                body: JSON.stringify(settings)
            })
            .then(response => response.json())
            .then(data => {
                if (data.success) {
                    showStatus('✅ Einstellungen erfolgreich gespeichert!', 'success');
                } else {
                    showStatus('❌ Fehler beim Speichern: ' + data.message, 'error');
                }
            })
            .catch(error => {
                showStatus('❌ Netzwerkfehler: ' + error, 'error');
            });
        });

        function showStatus(message, type) {
            const statusDiv = document.getElementById('statusMessage');
            statusDiv.textContent = message;
            statusDiv.className = 'status-message ' + type;
            statusDiv.style.display = 'block';
            
            setTimeout(() => {
                statusDiv.style.display = 'none';
            }, 3000);
        }
    </script>
</body>
</html>
)rawliteral";

String css = R"rawliteral(
* {
    margin: 0;
    padding: 0;
    box-sizing: border-box;
}

html {
    -webkit-text-size-adjust: none;
    text-size-adjust: none;
}

body {
    font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif;
    background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
    min-height: 100vh;
    padding: 20px;
}

.container {
    max-width: 600px;
    margin: 0 auto;
}

header {
    text-align: center;
    color: white;
    margin-bottom: 30px;
}

header h1 {
    font-size: 2.5em;
    margin-bottom: 10px;
    text-shadow: 2px 2px 4px rgba(0,0,0,0.3);
}

header p {
    opacity: 0.9;
    font-size: 1.1em;
}

.settings-card {
    background: white;
    border-radius: 15px;
    padding: 30px;
    box-shadow: 0 10px 30px rgba(0,0,0,0.2);
    backdrop-filter: blur(10px);
}

.settings-card h2 {
    color: #333;
    margin-bottom: 25px;
    text-align: center;
    font-size: 1.8em;
}

.sensor-grid,
.history-grid {
    display: grid;
    grid-template-columns: repeat(2, minmax(0, 1fr));
    gap: 16px;
}

.sensor-reading,
.history-reading {
    padding: 20px;
    border-radius: 10px;
    background: #f8f9fa;
}

.sensor-reading {
    text-align: center;
}

.sensor-reading h3,
.history-reading h3 {
    margin-bottom: 12px;
    color: #555;
}

.sensor-value {
    color: #667eea;
    font-size: 2em;
    font-weight: 700;
}

.reading-time {
    color: #777;
    font-size: 0.9em;
}

.history-heading {
    margin-top: 30px;
}

.history-reading p {
    margin: 8px 0;
}

.chart-reading {
    margin-bottom: 20px;
    padding: 12px;
    border-radius: 10px;
    background: #f8f9fa;
}

.chart-reading h3 {
    color: #555;
    margin-bottom: 8px;
}

.chart-reading canvas {
    width: 100%;
    height: 220px;
    display: block;
}

.page-actions {
    display: flex;
    flex-wrap: wrap;
    gap: 10px;
    margin-bottom: 20px;
}

.form-group {
    margin-bottom: 20px;
}

label {
    display: block;
    margin-bottom: 8px;
    font-weight: 600;
    color: #555;
}

input[type="text"],
input[type="number"],
input[type="password"] {
    width: 100%;
    padding: 12px 15px;
    border: 2px solid #e1e5e9;
    border-radius: 8px;
    font-size: 16px;
    transition: border-color 0.3s ease;
}

input[type="text"]:focus,
input[type="number"]:focus,
input[type="password"]:focus {
    outline: none;
    border-color: #667eea;
    box-shadow: 0 0 0 3px rgba(102, 126, 234, 0.1);
}

.checkbox-container {
    display: flex;
    align-items: center;
    cursor: pointer;
    font-weight: 600;
}

.checkbox-container input {
    margin-right: 10px;
    transform: scale(1.2);
}

.btn-primary,
.btn-secondary {
    padding: 12px 24px;
    border: none;
    border-radius: 8px;
    font-size: 16px;
    font-weight: 600;
    cursor: pointer;
    transition: all 0.3s ease;
    margin-right: 10px;
    margin-top: 10px;
}

.btn-secondary {
    display: inline-block;
    text-align: center;
    text-decoration: none;
}

.btn-primary {
    background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);
    color: white;
}

.btn-primary:hover {
    transform: translateY(-2px);
    box-shadow: 0 5px 15px rgba(102, 126, 234, 0.4);
}

.btn-secondary {
    background: #f8f9fa;
    color: #333;
    border: 2px solid #e1e5e9;
}

.btn-secondary:hover {
    background: #e9ecef;
    transform: translateY(-1px);
}

.status-message {
    margin-top: 20px;
    padding: 15px;
    border-radius: 8px;
    text-align: center;
    font-weight: 600;
    display: none;
}

.status-message.success {
    background: #d4edda;
    color: #155724;
    border: 1px solid #c3e6cb;
}

.status-message.error {
    background: #f8d7da;
    color: #721c24;
    border: 1px solid #f5c6cb;
}

@media (max-width: 768px) {
    html {
        font-size: 14px;
        font-size: clamp(5px, 3.5625vw, 14px);
    }

    body {
        padding: 1.14rem;
        font-size: 1rem;
    }

    .container {
        padding: 0;
        width: 100%;
    }
    
    .settings-card {
        padding: 1.43rem;
        width: 100%;
        border-radius: 1.07rem;
    }

    header {
        margin-bottom: 1.43rem;
    }
    
    header h1 {
        font-size: 1.29rem;
    }

    header p {
        font-size: 0.86rem;
    }

    .settings-card h2 {
        font-size: 1.14rem;
    }

    .sensor-grid,
    .history-grid {
        grid-template-columns: minmax(0, 1fr);
        gap: 1.14rem;
    }

    .sensor-reading,
    .history-reading {
        min-width: 0;
        width: 100%;
        padding: 1.43rem;
        border-radius: 0.71rem;
    }

    .sensor-value {
        font-size: 1.43rem;
    }

    .reading-time {
        font-size: 0.71rem;
        overflow-wrap: anywhere;
    }

    .sensor-reading h3,
    .history-reading h3 {
        margin-bottom: 0.86rem;
        font-size: 0.93rem;
        overflow-wrap: anywhere;
    }

    .history-reading p,
    label {
        font-size: 0.86rem;
    }

    .history-reading p {
        margin: 0.57rem 0;
    }

    .history-heading {
        margin-top: 2.14rem;
    }

    .form-group {
        margin-bottom: 1.43rem;
    }

    label {
        margin-bottom: 0.57rem;
    }

    input[type="text"],
    input[type="number"],
    input[type="password"] {
        padding: 0.86rem 1.07rem;
        border-radius: 0.57rem;
        font-size: 1rem;
    }

    .btn-primary,
    .btn-secondary {
        padding: 0.64rem 0.86rem;
        margin: 0.71rem 0.71rem 0 0;
        font-size: 0.86rem;
    }

    .page-actions {
        gap: 0.71rem;
        margin-bottom: 1.43rem;
    }

    .status-message {
        margin-top: 1.43rem;
        padding: 1.07rem;
        font-size: 0.86rem;
    }
}

@media (max-width: 480px) {
    body {
        padding: 0.86rem;
    }

    .settings-card {
        padding: 1.29rem 1.14rem;
        border-radius: 0.86rem;
    }

    .settings-card h2 {
        margin-bottom: 1.29rem;
        font-size: 1.07rem;
    }

    .sensor-reading,
    .history-reading {
        padding: 1.14rem;
    }

    .sensor-value {
        font-size: 1.29rem;
    }

    .page-actions {
        flex-direction: column;
        align-items: stretch;
        gap: 0.57rem;
    }

    .page-actions > .btn-primary,
    .page-actions > .btn-secondary,
    #settingsForm > .btn-primary,
    #settingsForm > .btn-secondary {
        display: block;
        width: 100%;
        margin: 0;
    }
}
)rawliteral";