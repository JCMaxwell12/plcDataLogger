#ifndef WEB_SERVER_MANAGER_H
#define WEB_SERVER_MANAGER_H

#include "config.h"
#include "StorageManager.h"
#include <ESPAsyncWebServer.h>

static AsyncWebServer server(80);

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><head><title>PLC Logger Control</title>
<style>body{font-family:Arial;margin:20px;background:#1e1e1e;color:#fff}
input,button{margin:5px 0;padding:8px;display:block;width:300px}
button{background:#007acc;color:#fff;border:none;cursor:pointer}
a{color:#4fc08d}</style></head><body>
<h2>WT32-ETH01 CIP Logger</h2>
<form action="/save" method="POST">
<label>IP:</label><input type="text" name="ip" value="%IP%">
<label>PLC IP:</label><input type="text" name="plcIp" value="%PLC_IP%">
<button type="submit">Save & Reboot</button>
</form>
<h3>File Manager</h3><div id="files">%FILE_LIST%</div>
</body></html>
)rawliteral";

class WebServerManager {
public:
    static void init() {
        server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
            String html = INDEX_HTML;
            html.replace("%IP%", sysCfg.ip);
            html.replace("%PLC_IP%", sysCfg.plcIp);
            
            String fileList = "";
            File dir = SD.open("/logs");
            while (File entry = dir.openNextFile()) {
                fileList += "<a href='/download?file=" + String(entry.name()) + "'>" + String(entry.name()) + "</a><br>";
                entry.close();
            }
            dir.close();
            html.replace("%FILE_LIST%", fileList);
            request->send(200, "text/html", html);
        });

        server.on("/save", HTTP_POST, [](AsyncWebServerRequest *request){
            if (request->hasParam("ip", true)) strlcpy(sysCfg.ip, request->getParam("ip", true)->value().c_str(), sizeof(sysCfg.ip));
            if (request->hasParam("plcIp", true)) strlcpy(sysCfg.plcIp, request->getParam("plcIp", true)->value().c_str(), sizeof(sysCfg.plcIp));
            StorageManager::saveConfig();
            request->send(200, "text/plain", "Saved. Rebooting...");
            delay(1000);
            ESP.restart();
        });

        server.on("/download", HTTP_GET, [](AsyncWebServerRequest *request){
            if (request->hasParam("file")) {
                String fileName = "/logs/" + request->getParam("file")->value();
                if (SD.exists(fileName)) {
                    request->send(SD, fileName, "text/csv", true);
                    return;
                }
            }
            request->send(404, "text/plain", "File Not Found");
        });

        server.begin();
    }
};

#endif