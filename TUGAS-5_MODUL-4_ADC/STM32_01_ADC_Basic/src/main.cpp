#include <Arduino.h>

// ADC input pins
#define POT_PIN PA0
#define LDR_PIN PA1

// Use PWM-capable pin for LED output (external LED recommended)
#define LED_PWM_PIN PB0

// FTDI UART on Bluepill: USART1 -> TX=PA9, RX=PA10
#define FTDI_BAUDRATE 115200

HardwareSerial &SerialFTDI = Serial1;

void setup() {
    SerialFTDI.begin(FTDI_BAUDRATE);

    pinMode(LED_PWM_PIN, OUTPUT);
    analogWrite(LED_PWM_PIN, 0);

    analogReadResolution(12);

    delay(1000);
    SerialFTDI.println("Program ADC Polling STM32F1 - Pot + LDR");
    SerialFTDI.println("Format: POT(raw,mV), LDR(raw,mV), response(us)");
}

void loop() {
    // Response time starts before polling both ADC channels.
    uint32_t tStart = micros();

    uint16_t potRaw = analogRead(POT_PIN);
    uint16_t ldrRaw = analogRead(LDR_PIN);

    // Example LED response: brightness follows average of POT and LDR.
    uint16_t avgRaw = (potRaw + ldrRaw) / 2;
    uint8_t ledDuty = map(avgRaw, 0, 4095, 0, 255);
    analogWrite(LED_PWM_PIN, ledDuty);

    uint32_t responseUs = micros() - tStart;

    uint32_t potmV = (uint32_t)potRaw * 3300UL / 4095UL;
    uint32_t ldrmV = (uint32_t)ldrRaw * 3300UL / 4095UL;

    SerialFTDI.print("POT:");
    SerialFTDI.print(potRaw);
    SerialFTDI.print(" (");
    SerialFTDI.print(potmV);
    SerialFTDI.print(" mV), LDR:");
    SerialFTDI.print(ldrRaw);
    SerialFTDI.print(" (");
    SerialFTDI.print(ldrmV);
    SerialFTDI.print(" mV), response:");
    SerialFTDI.print(responseUs);
    SerialFTDI.println(" us");

    delay(200);
}
