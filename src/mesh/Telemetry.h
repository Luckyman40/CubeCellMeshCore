#pragma once
#include <Arduino.h>
#include "Bmp280.h"

/**
 * CubeCell Telemetry Module
 * Reads battery voltage, temperature, and system stats
 */

// CubeCell battery ADC workaround for framework 1.6.0
// getBatteryVoltage()/analogReadmV() broken: ch3 calibration not initialized

/**
 * Telemetry data structure
 */
struct TelemetryData {
    uint16_t batteryMv;     // Battery voltage in mV
    int16_t temperature;    // 0.1 degC, valid if hasSensor
    uint32_t pressurePa;    // Pa, valid if hasSensor
    bool hasSensor;         // BMP280/BME280 answered on last read
    int8_t humidity;        // %RH, -1 without a BME280
    uint32_t uptime;        // Uptime in seconds
    uint32_t rxCount;       // Packets received
    uint32_t txCount;       // Packets transmitted
    uint32_t fwdCount;      // Packets forwarded
    uint32_t errorCount;    // Error count
    int16_t lastRssi;       // Last RSSI
    int8_t lastSnr;         // Last SNR (x4)
};

/**
 * Telemetry Manager Class
 */
class TelemetryManager {
private:
    TelemetryData data;
    uint32_t lastReadTime;
    uint32_t readInterval;

    // External stat pointers
    uint32_t* pRxCount;
    uint32_t* pTxCount;
    uint32_t* pFwdCount;
    uint32_t* pErrorCount;
    int16_t* pLastRssi;
    int8_t* pLastSnr;

public:
    TelemetryManager() : lastReadTime(0), readInterval(60000),
                         pRxCount(nullptr), pTxCount(nullptr),
                         pFwdCount(nullptr), pErrorCount(nullptr),
                         pLastRssi(nullptr), pLastSnr(nullptr) {
        memset(&data, 0, sizeof(data));
    }

    /**
     * Initialize telemetry with external stat pointers
     */
    void begin(uint32_t* rxCnt, uint32_t* txCnt, uint32_t* fwdCnt,
               uint32_t* errCnt, int16_t* rssi, int8_t* snr) {
        pRxCount = rxCnt;
        pTxCount = txCnt;
        pFwdCount = fwdCnt;
        pErrorCount = errCnt;
        pLastRssi = rssi;
        pLastSnr = snr;

        // Initial read
        update();
    }

    /**
     * Set read interval
     */
    void setInterval(uint32_t intervalMs) {
        readInterval = intervalMs;
    }

    /**
     * Check if update is needed
     */
    bool shouldUpdate() {
        return (millis() - lastReadTime) >= readInterval;
    }

    /**
     * Update all telemetry readings
     */
    void update() {
        readBattery();
        readTemperature();
        updateStats();
        lastReadTime = millis();
    }

    /**
     * Read battery voltage using framework getBatteryVoltage().
     * Uses analogReadmV() with 50-sample averaging + VBAT_ADC_CTL.
     */
    void readBattery() {
        #ifdef CUBECELL
        extern uint16_t getBatteryVoltage(void);
        data.batteryMv = getBatteryVoltage();
        // Apply ADC multiplier if set (tenths: 10=1.0x, 0=auto/skip)
        extern uint8_t configAdcMultiplier;
        if (configAdcMultiplier > 0 && configAdcMultiplier != 10) {
            data.batteryMv = (uint16_t)((uint32_t)data.batteryMv * configAdcMultiplier / 10);
        }
        #else
        data.batteryMv = 0;
        #endif
    }

    /**
     * Read temperature and pressure from the external BMP280
     */
    void readTemperature() {
        #ifdef CUBECELL
        data.hasSensor = bmp280Read(data.temperature, data.pressurePa, data.humidity);
        #endif
    }

    /**
     * Update statistics from external counters
     */
    void updateStats() {
        data.uptime = millis() / 1000;

        if (pRxCount) data.rxCount = *pRxCount;
        if (pTxCount) data.txCount = *pTxCount;
        if (pFwdCount) data.fwdCount = *pFwdCount;
        if (pErrorCount) data.errorCount = *pErrorCount;
        if (pLastRssi) data.lastRssi = *pLastRssi;
        if (pLastSnr) data.lastSnr = *pLastSnr;
    }

    /**
     * Get battery voltage in mV
     */
    uint16_t getBatteryMv() const {
        return data.batteryMv;
    }

    /**
     * Get battery percentage (rough estimate)
     * Based on typical LiPo discharge curve
     */
    uint8_t getBatteryPercent() const {
        if (data.batteryMv >= 4200) return 100;
        if (data.batteryMv <= 3300) return 0;

        // Linear approximation between 3.3V (0%) and 4.2V (100%)
        return (uint8_t)(((data.batteryMv - 3300) * 100) / 900);
    }

    bool hasSensor() const { return data.hasSensor; }
    int16_t getTemperature() const { return data.temperature; }  // 0.1 degC
    uint32_t getPressurePa() const { return data.pressurePa; }
    int8_t getHumidity() const { return data.humidity; }

    /**
     * Get uptime in seconds
     */
    uint32_t getUptime() const {
        return data.uptime;
    }

    /**
     * Get full telemetry data
     */
    const TelemetryData* getData() const {
        return &data;
    }

    /**
     * Format uptime as string (HH:MM:SS)
     */
    void formatUptime(char* buf, size_t len) const {
        uint32_t sec = data.uptime;
        uint32_t min = sec / 60;
        uint32_t hr = min / 60;
        uint32_t days = hr / 24;

        if (days > 0) {
            snprintf(buf, len, "%lud %02lu:%02lu:%02lu",
                    days, hr % 24, min % 60, sec % 60);
        } else {
            snprintf(buf, len, "%02lu:%02lu:%02lu",
                    hr, min % 60, sec % 60);
        }
    }

};
