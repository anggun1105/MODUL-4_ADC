#include <Arduino.h>

const int POT_PIN = 34; // GPIO 34, ADC1
const int LDR_PIN = 4;  // GPIO 4, ADC2

const int NUM_SAMPLES = 60;
const int SAMPLE_DELAY_US = 20;

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("ESP32 ADC Multi-Channel: Potensiometer (ADC1) + LDR (ADC2)");

    analogReadResolution(12);
    analogSetPinAttenuation(POT_PIN, ADC_11db);
    analogSetPinAttenuation(LDR_PIN, ADC_11db);
    pinMode(POT_PIN, INPUT);
    pinMode(LDR_PIN, INPUT);
}

void loop() {
    uint32_t sum_pot = 0;
    uint32_t sum_ldr = 0;
    uint32_t start_time = micros();

    for (int i = 0; i < NUM_SAMPLES; i++) {
        sum_pot += analogRead(POT_PIN);
        sum_ldr += analogRead(LDR_PIN);
        delayMicroseconds(SAMPLE_DELAY_US);
    }

    uint32_t end_time = micros();
    uint32_t response_time = end_time - start_time;

    uint32_t avg_pot = sum_pot / NUM_SAMPLES;
    uint32_t avg_ldr = sum_ldr / NUM_SAMPLES;

    Serial.printf("ADC1 (POT): %4d | ADC2 (LDR): %4d | Time Respon: %4d us\n",
                  avg_pot, avg_ldr, response_time);

    delay(1000);
}
