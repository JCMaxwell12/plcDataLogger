#ifndef STORAGE_MANAGER_H
#define STORAGE_MANAGER_H

#include "config.h"
#include <LittleFS.h>
#include <SD.h>
#include <SPI.h>
#include <ArduinoJson.h>

class StorageManager {
public:
    static void init() {
        if (!LittleFS.begin(true)) Serial.println("LittleFS Mount Failed");
        
        SPI.begin(SD_SCK_PIN, SD_MISO_PIN, SD_MOSI_PIN, SD_CS_PIN);
        if (!SD.begin(SD_CS_PIN)) {
            Serial.println("SD Card Mount Failed");
            currentState = SD_ERROR;
        } else {
            if (!SD.exists("/logs")) SD.mkdir("/logs");
        }
    }

    static bool loadConfig() {
        if (!LittleFS.exists("/config.json")) return false;
        File file = LittleFS.open("/config.json", "r");
        if (!file) return false;

        JsonDocument doc;
        DeserializationError err = deserializeJson(doc, file);
        file.close();
        if (err) return false;

        sysCfg.useDHCP = doc["useDHCP"] | false;
        strlcpy(sysCfg.ip, doc["ip"] | DEFAULT_IP, sizeof(sysCfg.ip));
        strlcpy(sysCfg.subnet, doc["subnet"] | DEFAULT_SUBNET, sizeof(sysCfg.subnet));
        strlcpy(sysCfg.gateway, doc["gateway"] | DEFAULT_GW, sizeof(sysCfg.gateway));
        strlcpy(sysCfg.dns, doc["dns"] | DEFAULT_DNS, sizeof(sysCfg.dns));
        strlcpy(sysCfg.plcIp, doc["plcIp"] | "192.168.1.10", sizeof(sysCfg.plcIp));
        sysCfg.pollIntervalMs = doc["pollIntervalMs"] | 1000;
        sysCfg.triggerMode = doc["triggerMode"] | false;
        sysCfg.maxFileSizeKB = doc["maxFileSizeKB"] | 2048;
        sysCfg.maxSdUsagePercent = doc["maxSdUsagePercent"] | 85;
        
        return true;
    }

    static void saveConfig() {
        JsonDocument doc;
        doc["useDHCP"] = sysCfg.useDHCP;
        doc["ip"] = sysCfg.ip;
        doc["subnet"] = sysCfg.subnet;
        doc["gateway"] = sysCfg.gateway;
        doc["dns"] = sysCfg.dns;
        doc["plcIp"] = sysCfg.plcIp;
        doc["pollIntervalMs"] = sysCfg.pollIntervalMs;
        doc["triggerMode"] = sysCfg.triggerMode;
        doc["maxFileSizeKB"] = sysCfg.maxFileSizeKB;
        doc["maxSdUsagePercent"] = sysCfg.maxSdUsagePercent;

        File file = LittleFS.open("/config.json", "w");
        if (file) {
            serializeJson(doc, file);
            file.close();
        }
    }

    static void wipeConfig() {
        LittleFS.remove("/config.json");
    }

    static void enforceRetention() {
        uint64_t totalBytes = SD.totalBytes();
        uint64_t usedBytes = SD.usedBytes();
        if (totalBytes == 0) return;

        uint8_t usage = (usedBytes * 100) / totalBytes;
        if (usage >= sysCfg.maxSdUsagePercent) {
            File dir = SD.open("/logs");
            File oldestFile;
            String oldestName = "";
            uint32_t oldestTime = 0xFFFFFFFF;

            while (File entry = dir.openNextFile()) {
                if (!entry.isDirectory()) {
                    uint32_t t = entry.getLastWrite();
                    if (t < oldestTime) {
                        oldestTime = t;
                        oldestName = entry.path();
                    }
                }
                entry.close();
            }
            dir.close();

            if (oldestName.length() > 0) {
                SD.remove(oldestName);
            }
        }
    }

    static void writeLog(const LogEntry& entry) {
        enforceRetention();

        static char currentFileName[32] = "";
        if (currentFileName[0] == '\0') {
            snprintf(currentFileName, sizeof(currentFileName), "/logs/log_%lu.csv", entry.timestamp);
        }

        File file = SD.open(currentFileName, FILE_APPEND);
        if (!file || file.size() >= (sysCfg.maxFileSizeKB * 1024)) {
            if (file) file.close();
            snprintf(currentFileName, sizeof(currentFileName), "/logs/log_%lu.csv", entry.timestamp);
            file = SD.open(currentFileName, FILE_WRITE);
            if (file) file.println("Timestamp,JSON_Data");
        }

        if (file) {
            file.printf("%lu,\"%s\"\n", entry.timestamp, entry.payload);
            file.close();
        } else {
            currentState = SD_ERROR;
        }
    }
};

#endif