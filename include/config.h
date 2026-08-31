#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>
#include <CRGB.h>

// Hardware Pin Definitions (WT32-ETH01)
#define ETH_PHY_ADDR  1
#define ETH_PHY_POWER 16
#define ETH_PHY_MDC   23
#define ETH_PHY_MDIO  18
#define ETH_PHY_TYPE  ETH_PHY_LAN8720
#define ETH_CLK_MODE  ETH_CLOCK_GPIO0_IN

#define SD_CS_PIN     4
#define SD_MOSI_PIN   15
#define SD_MISO_PIN   2
#define SD_SCK_PIN    14
#define LED_PIN       12
#define RESET_BTN_PIN 35

// Default Fallback Network
#define DEFAULT_IP      "192.168.1.50"
#define DEFAULT_SUBNET  "255.255.255.0"
#define DEFAULT_GW      "192.168.1.1"
#define DEFAULT_DNS     "192.168.1.1"

enum SystemState { 
    BOOT, 
    NET_DEFAULT, 
    NET_CONNECTED, 
    CIP_ACTIVE, 
    CIP_DROP, 
    SD_ERROR, 
    RESET_FLASH 
};

struct SystemConfig {
    bool useDHCP = false;
    char ip[16] = DEFAULT_IP;
    char subnet[16] = DEFAULT_SUBNET;
    char gateway[16] = DEFAULT_GW;
    char dns[16] = DEFAULT_DNS;
    char plcIp[16] = "192.168.1.10";
    uint16_t pollIntervalMs = 1000;
    bool triggerMode = false;
    uint32_t maxFileSizeKB = 2048;
    uint8_t maxSdUsagePercent = 85;
    char readTags[5][32] = {"Tag_Bool", "Tag_Int", "Tag_Real", "Tag_UDT", ""};
    char triggerTag[32] = "PLC_Log_Trigger";
    char ackTag[32] = "PLC_Log_Ack";
    char statusTag[32] = "ESP_Status_Code";
};

struct LogEntry {
    uint32_t timestamp;
    char payload[512];
};

extern SystemConfig sysCfg;
extern volatile SystemState currentState;
extern QueueHandle_t dataQueue;

#endif