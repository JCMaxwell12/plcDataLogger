#ifndef PLC_MANAGER_H
#define PLC_MANAGER_H

#include "config.h"
#include <libplctag.h>
#include <ArduinoJson.h>

class PLCManager {
private:
    static String buildPath(const char* tagName, const char* typeStr = "DINT", uint16_t elemSize = 4) {
        String path = "protocol=ab_eip&gateway=" + String(sysCfg.plcIp) + 
                     "&path=1,0&cpu=Logix&elem_size=" + String(elemSize) + 
                     "&elem_count=1&name=" + String(tagName);
        return path;
    }

public:
    static bool readAllTags(LogEntry& outEntry) {
        JsonDocument doc;
        bool readSuccess = true;

        for (int i = 0; i < 5; i++) {
            if (strlen(sysCfg.readTags[i]) == 0) continue;

            String pathStr = buildPath(sysCfg.readTags[i]);
            int32_t tag = plc_tag_create(pathStr.c_str(), 2000);

            if (tag < 0) {
                readSuccess = false;
                break;
            }

            int status = plc_tag_read(tag, 2000);
            if (status == PLCTAG_STATUS_OK) {
                // Parse standard primitive numeric type example (DINT/REAL auto-cast)
                if (i == 0) doc[sysCfg.readTags[i]] = (bool)plc_tag_get_uint8(tag, 0);
                else if (i == 1) doc[sysCfg.readTags[i]] = plc_tag_get_int32(tag, 0);
                else if (i == 2) doc[sysCfg.readTags[i]] = plc_tag_get_float32(tag, 0);
                else {
                    // UDT Array/Structure nested JSON packing mock
                doc[sysCfg.readTags[i]]["field1"] = plc_tag_get_int32(tag, 0);
                doc[sysCfg.readTags[i]]["field2"] = plc_tag_get_float32(tag, 4);
                }
            } else {
                readSuccess = false;
            }
            plc_tag_destroy(tag);
            if (!readSuccess) break;
        }

        if (readSuccess) {
            outEntry.timestamp = millis() / 1000;
            serializeJson(doc, outEntry.payload, sizeof(outEntry.payload));
            return true;
        }

        return false;
    }

    static void setStatusTag(int statusVal) {
        String pathStr = buildPath(sysCfg.statusTag, "INT", 2);
        int32_t tag = plc_tag_create(pathStr.c_str(), 1000);
        if (tag > 0) {
            if (plc_tag_read(tag, 1000) == PLCTAG_STATUS_OK) {
                plc_tag_set_int16(tag, 0, (int16_t)statusVal);
                plc_tag_write(tag, 1000);
            }
            plc_tag_destroy(tag);
        }
    }

    static bool checkTrigger() {
        String pathStr = buildPath(sysCfg.triggerTag, "BOOL", 1);
        int32_t tag = plc_tag_create(pathStr.c_str(), 1000);
        bool trig = false;
        if (tag > 0) {
            if (plc_tag_read(tag, 1000) == PLCTAG_STATUS_OK) {
                trig = plc_tag_get_uint8(tag, 0) > 0;
            }
            plc_tag_destroy(tag);
        }
        return trig;
    }

    static void setAck(bool val) {
        String pathStr = buildPath(sysCfg.ackTag, "BOOL", 1);
        int32_t tag = plc_tag_create(pathStr.c_str(), 1000);
        if (tag > 0) {
            if (plc_tag_read(tag, 1000) == PLCTAG_STATUS_OK) {
                plc_tag_set_uint8(tag, 0, val ? 1 : 0);
                plc_tag_write(tag, 1000);
            }
            plc_tag_destroy(tag);
        }
    }
};

#endif