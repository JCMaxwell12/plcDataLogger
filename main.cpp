#include "config.h"
#include "StorageManager.h"
#include "PLCManager.h"
#include "WebServerManager.h"

SystemConfig sysCfg;
volatile SystemState currentState = BOOT;
QueueHandle_t dataQueue;
CRGB leds[1];

void WiFiEvent(WiFiEvent_t event) {
    switch (event) {
        case ARDUINO_EVENT_ETH_START:
            ETH.setHostname("esp32-cip-logger");
            break;
        case ARDUINO_EVENT_ETH_CONNECTED:
            break;
        case ARDUINO_EVENT_ETH_GOT_IP:
            if (currentState != NET_DEFAULT) currentState = NET_CONNECTED;
            break;
        case ARDUINO_EVENT_ETH_DISCONNECTED:
        case ARDUINO_EVENT_ETH_STOP:
            currentState = CIP_DROP;
            break;
        default: break;
    }
}

// --- Task 1: EtherNet/IP CIP Poller (Core 1) ---
void TaskPLC(void *pvParameters) {
    LogEntry logData;
    for (;;) {
        if (currentState == NET_CONNECTED || currentState == CIP_ACTIVE || currentState == CIP_DROP) {
            if (sysCfg.triggerMode) {
                if (PLCManager::checkTrigger()) {
                    if (PLCManager::readAllTags(logData)) {
                        xQueueSend(dataQueue, &logData, pdMS_TO_TICKS(100));
                        PLCManager::setAck(true);
                        while (PLCManager::checkTrigger()) vTaskDelay(pdMS_TO_TICKS(50));
                        PLCManager::setAck(false);
                        currentState = CIP_ACTIVE;
                    } else {
                        currentState = CIP_DROP;
                    }
                }
            } else {
                if (PLCManager::readAllTags(logData)) {
                    if (xQueueSend(dataQueue, &logData, pdMS_TO_TICKS(50)) != pdPASS) {
                        currentState = SD_ERROR;
                    } else {
                        currentState = CIP_ACTIVE;
                    }
                } else {
                    currentState = CIP_DROP;
                }
            }
            PLCManager::setStatusTag((int)currentState);
        }
        vTaskDelay(pdMS_TO_TICKS(sysCfg.pollIntervalMs));
    }
}

// --- Task 2: SD Writer & Log Engine (Core 0) ---
void TaskSD(void *pvParameters) {
    LogEntry incomingEntry;
    for (;;) {
        if (xQueueReceive(dataQueue, &incomingEntry, portMAX_DELAY)) {
            StorageManager::writeLog(incomingEntry);
        }
    }
}

// --- Task 3: UI, System LED, & Network Reset Switch (Core 0) ---
void TaskSystem(void *pvParameters) {
    pinMode(RESET_BTN_PIN, INPUT_PULLUP);
    uint32_t btnPressStart = 0;

    for (;;) {
        // Physical Button Network Wipe Logic
        if (digitalRead(RESET_BTN_PIN) == LOW) {
            if (btnPressStart == 0) btnPressStart = millis();
            else if (millis() - btnPressStart > 3000) {
                currentState = RESET_FLASH;
                StorageManager::wipeConfig();
                vTaskDelay(pdMS_TO_TICKS(2000));
                ESP.restart();
            }
        } else {
            btnPressStart = 0;
        }

        // WS2812B RGB Output Driver State Machine
        switch (currentState) {
            case CIP_ACTIVE:    leds[0] = CRGB::Green; break;
            case NET_CONNECTED: leds[0] = CRGB::Blue; break;
            case CIP_DROP:      leds[0] = CRGB::Yellow; break;
            case SD_ERROR:      leds[0] = CRGB::Red; break;
            case NET_DEFAULT:   leds[0] = CRGB::Purple; break;
            case RESET_FLASH:   leds[0] = (millis() % 200 < 100) ? CRGB::White : CRGB::Black; break;
            default:            leds[0] = CRGB::Black; break;
        }
        FastLED.show();
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

void setup() {
    Serial.begin(115200);
    FastLED.addLeds<WS2812B, LED_PIN, GRB>(leds, 1);
    
    dataQueue = xQueueCreate(30, sizeof(LogEntry));
    
    StorageManager::init();
    
    WiFi.onEvent(WiFiEvent);
    
    if (StorageManager::loadConfig()) {
        IPAddress ip, gw, sn, dns;
        ip.fromString(sysCfg.ip);
        gw.fromString(sysCfg.gateway);
        sn.fromString(sysCfg.subnet);
        dns.fromString(sysCfg.dns);
        
        if (!sysCfg.useDHCP) {
            ETH.config(ip, gw, sn, dns);
        }
    } else {
        currentState = NET_DEFAULT;
        IPAddress ip;
        ip.fromString(DEFAULT_IP);
        ETH.config(ip, IPAddress(192,168,1,1), IPAddress(255,255,255,0), IPAddress(192,168,1,1));
    }

    ETH.begin(ETH_PHY_ADDR, ETH_PHY_POWER, ETH_PHY_MDC, ETH_PHY_MDIO, ETH_PHY_TYPE, ETH_CLK_MODE);
    
    WebServerManager::init();

    // Create FreeRTOS Workers
    xTaskCreatePinnedToCore(TaskSystem, "TaskSystem", 4096, NULL, 1, NULL, 0);
    xTaskCreatePinnedToCore(TaskSD,     "TaskSD",     8192, NULL, 2, NULL, 0);
    xTaskCreatePinnedToCore(TaskPLC,    "TaskPLC",    8192, NULL, 3, NULL, 1);
}

void loop() { 
    vTaskDelete(NULL); 
}