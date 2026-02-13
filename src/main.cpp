/**
 * BETT Gate Transmitter
 *
 * ESP32 + CC1101 @ 433.92 MHz
 * Transmits BETT protocol key when trigger input is HIGH
 *
 * Wiring - ESP32-C3 Super Mini:
 *   CC1101 CSN  -> GPIO 7
 *   CC1101 SCK  -> GPIO 4
 *   CC1101 MOSI -> GPIO 6
 *   CC1101 MISO -> GPIO 5
 *   CC1101 GDO0 -> GPIO 3 (TX data)
 *   CC1101 VCC  -> 3.3V (NOT 5V!)
 *   CC1101 GND  -> GND
 *
 *   Loxone Relay:
 *     COM -> 3.3V
 *     NO  -> GPIO 10 (trigger)
 *
 * Wiring - ESP32 DevKit V4:
 *   CC1101 CSN  -> GPIO 5
 *   CC1101 SCK  -> GPIO 18
 *   CC1101 MOSI -> GPIO 23
 *   CC1101 MISO -> GPIO 19
 *   CC1101 GDO0 -> GPIO 2 (TX data)
 *   CC1101 VCC  -> 3.3V (NOT 5V!)
 *   CC1101 GND  -> GND
 *
 *   Loxone Relay:
 *     COM -> 3.3V
 *     NO  -> GPIO 15 (trigger)
 */

#include <Arduino.h>
#include <ELECHOUSE_CC1101_SRC_DRV.h>
#include <WiFi.h>
#include <esp_bt.h>
#include <esp_wifi.h>

// =============================================================================
// Pin Definitions (board-specific)
// =============================================================================
#if defined(CONFIG_IDF_TARGET_ESP32C3)
    // ESP32-C3 Super Mini pinout
    #define CC1101_CS_PIN   7   // SPI CS
    #define CC1101_SCK_PIN  4   // SPI Clock
    #define CC1101_MOSI_PIN 6   // SPI MOSI
    #define CC1101_MISO_PIN 5   // SPI MISO
    #define GDO0_PIN        3   // TX data - OOK carrier control
    #define TRIGGER_PIN     10  // Relay input (HIGH = transmit)
#else
    // ESP32 DevKit V4 pinout (VSPI)
    #define CC1101_CS_PIN   5   // SPI CS
    #define CC1101_SCK_PIN  18  // SPI Clock
    #define CC1101_MOSI_PIN 23  // SPI MOSI
    #define CC1101_MISO_PIN 19  // SPI MISO
    #define GDO0_PIN        2   // TX data - OOK carrier control
    #define TRIGGER_PIN     15  // Relay input (HIGH = transmit)
#endif

// =============================================================================
// BETT Protocol Parameters
// =============================================================================
#define BETT_BITS   18      // Number of data bits

// BETT_KEY must be defined in config.h
// Copy config.h.example to config.h and set your key
#if __has_include("config.h")
    #include "config.h"
#endif

#ifndef BETT_KEY
    #error "BETT_KEY not defined. Copy config.h.example to config.h and set your key."
#endif

// Mask to 18 bits (matches Flipper Zero)
#define BETT_KEY_MASKED (BETT_KEY & 0x3FFFF)

// =============================================================================
// Timing Constants (from Flipper Zero bett.c)
// =============================================================================
#define TE_SHORT    340         // 340 us
#define TE_LONG     2000        // 2000 us (NOT TE*2!)
#define TE_GAP      (TE_LONG * 7)  // 14000 us inter-frame gap

// =============================================================================
// Transmission Functions
// =============================================================================

/**
 * Send a single bit using OOK modulation (Flipper Zero timing)
 * Bit 1: long HIGH (2000us) + short LOW (340us)
 * Bit 0: short HIGH (340us) + long LOW (2000us)
 */
void sendBit(bool bitVal, uint32_t extraLow = 0) {
    if (bitVal) {
        // Bit 1: long HIGH, short LOW
        digitalWrite(GDO0_PIN, HIGH);
        delayMicroseconds(TE_LONG);             // 2000 us
        digitalWrite(GDO0_PIN, LOW);
        delayMicroseconds(TE_SHORT + extraLow); // 340 us + extra
    } else {
        // Bit 0: short HIGH, long LOW
        digitalWrite(GDO0_PIN, HIGH);
        delayMicroseconds(TE_SHORT);            // 340 us
        digitalWrite(GDO0_PIN, LOW);
        delayMicroseconds(TE_LONG + extraLow);  // 2000 us + extra
    }
}

/**
 * Send one complete BETT frame (18 data bits)
 * Bits are sent MSB first
 * Last bit includes inter-frame gap in its LOW period
 */
void sendBETTFrame() {
    // Send bits 17 down to 1 (MSB first, excluding LSB)
    for (int i = BETT_BITS - 1; i > 0; i--) {
        bool bit = (BETT_KEY_MASKED >> i) & 1;
        sendBit(bit);
    }
    // Send bit 0 (LSB) with extended LOW for inter-frame gap
    bool lastBit = BETT_KEY_MASKED & 1;
    sendBit(lastBit, TE_GAP);  // Add 14000us to LOW period
}

void setup() {
    Serial.begin(115200);
    delay(1000);

    Serial.println();
    Serial.println("========================================");
    Serial.println("   BETT Gate Transmitter");
    Serial.println("========================================");

    // Disable WiFi and Bluetooth to reduce power and timing jitter
    Serial.println("[INIT] Disabling WiFi...");
    WiFi.mode(WIFI_OFF);
    esp_wifi_stop();

    Serial.println("[INIT] Disabling Bluetooth...");
    esp_bt_controller_disable();

    // Configure SPI pins for CC1101
    Serial.println("[INIT] Configuring SPI pins...");
    Serial.printf("  SCK=%d, MISO=%d, MOSI=%d, CS=%d\n",
                  CC1101_SCK_PIN, CC1101_MISO_PIN, CC1101_MOSI_PIN, CC1101_CS_PIN);
    Serial.flush();
    ELECHOUSE_cc1101.setSpiPin(CC1101_SCK_PIN, CC1101_MISO_PIN, CC1101_MOSI_PIN, CC1101_CS_PIN);

    // Initialize CC1101
    Serial.println("[INIT] Initializing CC1101...");
    Serial.flush();

    ELECHOUSE_cc1101.Init();

    if (ELECHOUSE_cc1101.getCC1101()) {
        Serial.println("[OK] CC1101 detected");
    } else {
        Serial.println("[WARN] CC1101 not responding, check wiring");
    }
    ELECHOUSE_cc1101.setCCMode(0);      // RAW async mode (bit-bang via GDO0)
    ELECHOUSE_cc1101.setModulation(2);  // ASK/OOK modulation
    ELECHOUSE_cc1101.setMHZ(433.92);
    ELECHOUSE_cc1101.setPA(12);         // TX power +12 dBm
    ELECHOUSE_cc1101.setGDO0(GDO0_PIN); // Tell library which GPIO is GDO0
    ELECHOUSE_cc1101.SetTx();           // Switch to transmit mode

    // Configure GDO0 as output for OOK modulation
    pinMode(GDO0_PIN, OUTPUT);
    digitalWrite(GDO0_PIN, LOW);        // Carrier off initially

    // Configure trigger pin as input (from Loxone relay)
    pinMode(TRIGGER_PIN, INPUT_PULLDOWN);

    // Print configuration
    Serial.println();
    Serial.println("[CONFIG]");
    Serial.printf("  Frequency:    433.92 MHz\n");
    Serial.printf("  Protocol:     BETT\n");
    Serial.printf("  Key:          0x%05lX\n", (unsigned long)BETT_KEY_MASKED);
    Serial.printf("  Bits:         %d\n", BETT_BITS);
    Serial.printf("  Timing:       %d/%d us (short/long)\n", TE_SHORT, TE_LONG);
    Serial.println();
    Serial.println("[PINS]");
    Serial.printf("  SPI CS:       GPIO %d\n", CC1101_CS_PIN);
    Serial.printf("  SPI SCK:      GPIO %d\n", CC1101_SCK_PIN);
    Serial.printf("  SPI MOSI:     GPIO %d\n", CC1101_MOSI_PIN);
    Serial.printf("  SPI MISO:     GPIO %d\n", CC1101_MISO_PIN);
    Serial.printf("  GDO0 (TX):    GPIO %d\n", GDO0_PIN);
    Serial.printf("  Trigger:      GPIO %d\n", TRIGGER_PIN);
    Serial.println();
    Serial.println("[READY] Waiting for trigger (relay HIGH)...");
    Serial.println();
}

// =============================================================================
// Trigger Debounce
// =============================================================================
#define DEBOUNCE_MS 100  // Signal must be stable for this long before state change

static bool transmitting = false;
static unsigned long stateChangeSince = 0;
static bool lastPinState = false;

void loop() {
    bool pinHigh = digitalRead(TRIGGER_PIN) == HIGH;
    unsigned long now = millis();

    // Detect pin state change
    if (pinHigh != lastPinState) {
        stateChangeSince = now;
        lastPinState = pinHigh;
    }

    // Check if state has been stable long enough
    bool stableHigh = pinHigh && (now - stateChangeSince >= DEBOUNCE_MS);
    bool stableLow = !pinHigh && (now - stateChangeSince >= DEBOUNCE_MS);

    // Start transmitting after stable HIGH
    if (!transmitting && stableHigh) {
        transmitting = true;
        Serial.println("[TX] Trigger ON - transmitting...");
    }

    // Stop transmitting after stable LOW
    if (transmitting && stableLow) {
        transmitting = false;
        Serial.println("[TX] Trigger OFF - idle");
    }

    // Transmit while active
    if (transmitting) {
        // Send a burst of 10 frames
        for (int i = 0; i < 10; i++) {
            sendBETTFrame();
        }
    }

    // Feed the watchdog timer
    yield();
}
