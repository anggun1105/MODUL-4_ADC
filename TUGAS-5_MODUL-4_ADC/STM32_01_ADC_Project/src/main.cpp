#include <Arduino.h>
#include <stm32f1xx_hal.h>

// ADC input pins
#define POT_PIN PA0
#define LDR_PIN PA1

// Use PWM-capable pin for LED output (external LED recommended)
#define LED_PWM_PIN PB0

// Ultrasonic sensor pins (HC-SR04 style)
#define US_TRIG_PIN PB10
#define US_ECHO_PIN PB11

// FTDI UART on Bluepill: USART1 -> TX=PA9, RX=PA10
#define FTDI_BAUDRATE 115200

HardwareSerial &SerialFTDI = Serial1;

ADC_HandleTypeDef hadc1;
DMA_HandleTypeDef hdma_adc1;

volatile uint16_t adcBuffer[2] = {0, 0};
float lastDistanceCm = -1.0f;
bool distanceValid = false;
bool interruptMode = false;
uint32_t lastTrigUs = 0;

static const uint32_t ECHO_TIMEOUT_US = 30000;
static const float DISTANCE_THRESHOLD_CM = 5.0f;

static void errorStop(const char *message) {
    SerialFTDI.println(message);
    while (true) {
        delay(1000);
    }
}

static void initAdcDma() {
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_ADC1_CLK_ENABLE();
    __HAL_RCC_DMA1_CLK_ENABLE();

    GPIO_InitTypeDef gpioInit = {0};
    gpioInit.Pin = GPIO_PIN_0 | GPIO_PIN_1;
    gpioInit.Mode = GPIO_MODE_ANALOG;
    HAL_GPIO_Init(GPIOA, &gpioInit);

    hdma_adc1.Instance = DMA1_Channel1;
    hdma_adc1.Init.Direction = DMA_PERIPH_TO_MEMORY;
    hdma_adc1.Init.PeriphInc = DMA_PINC_DISABLE;
    hdma_adc1.Init.MemInc = DMA_MINC_ENABLE;
    hdma_adc1.Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
    hdma_adc1.Init.MemDataAlignment = DMA_MDATAALIGN_HALFWORD;
    hdma_adc1.Init.Mode = DMA_CIRCULAR;
    hdma_adc1.Init.Priority = DMA_PRIORITY_HIGH;

    if (HAL_DMA_Init(&hdma_adc1) != HAL_OK) {
        errorStop("DMA init failed");
    }

    hadc1.Instance = ADC1;
    hadc1.Init.ScanConvMode = ADC_SCAN_ENABLE;
    hadc1.Init.ContinuousConvMode = ENABLE;
    hadc1.Init.DiscontinuousConvMode = DISABLE;
    hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    hadc1.Init.NbrOfConversion = 2;

    __HAL_LINKDMA(&hadc1, DMA_Handle, hdma_adc1);

    if (HAL_ADC_Init(&hadc1) != HAL_OK) {
        errorStop("ADC init failed");
    }

    ADC_ChannelConfTypeDef channelConfig = {0};
    channelConfig.Channel = ADC_CHANNEL_0;
    channelConfig.Rank = ADC_REGULAR_RANK_1;
    channelConfig.SamplingTime = ADC_SAMPLETIME_239CYCLES_5;
    if (HAL_ADC_ConfigChannel(&hadc1, &channelConfig) != HAL_OK) {
        errorStop("ADC channel 0 config failed");
    }

    channelConfig.Channel = ADC_CHANNEL_1;
    channelConfig.Rank = ADC_REGULAR_RANK_2;
    if (HAL_ADC_ConfigChannel(&hadc1, &channelConfig) != HAL_OK) {
        errorStop("ADC channel 1 config failed");
    }

    if (HAL_ADCEx_Calibration_Start(&hadc1) != HAL_OK) {
        errorStop("ADC calibration failed");
    }

    if (HAL_ADC_Start_DMA(&hadc1, (uint32_t *)adcBuffer, 2) != HAL_OK) {
        errorStop("ADC DMA start failed");
    }
}

static void triggerUltrasonic() {
    digitalWrite(US_TRIG_PIN, LOW);
    delayMicroseconds(2);
    digitalWrite(US_TRIG_PIN, HIGH);
    delayMicroseconds(10);
    digitalWrite(US_TRIG_PIN, LOW);
}

static void updateDistanceReading() {
    triggerUltrasonic();
    uint32_t pulseUs = pulseIn(US_ECHO_PIN, HIGH, ECHO_TIMEOUT_US);

    if (pulseUs > 0) {
        lastDistanceCm = (float)pulseUs / 58.0f;
        distanceValid = true;
    } else {
        lastDistanceCm = -1.0f;
        distanceValid = false;
    }
}

void setup() {
    SerialFTDI.begin(FTDI_BAUDRATE);

    pinMode(LED_PWM_PIN, OUTPUT);
    analogWrite(LED_PWM_PIN, 0);

    pinMode(US_TRIG_PIN, OUTPUT);
    pinMode(US_ECHO_PIN, INPUT);
    digitalWrite(US_TRIG_PIN, LOW);

    initAdcDma();

    delay(1000);
    SerialFTDI.println("Program ADC DMA STM32F1 - Pot + LDR");
    SerialFTDI.println("Format: POT(raw,mV), LDR(raw,mV), Dist(cm), response(us)");
}

void loop() {
    if ((micros() - lastTrigUs) >= 60000UL) {
        updateDistanceReading();
        lastTrigUs = micros();
    }

    if (distanceValid && (lastDistanceCm < DISTANCE_THRESHOLD_CM) && !interruptMode) {
        interruptMode = true;
        analogWrite(LED_PWM_PIN, 0);
        SerialFTDI.println("interrupted");
    }

    if (interruptMode) {
        if (distanceValid && (lastDistanceCm > DISTANCE_THRESHOLD_CM)) {
            interruptMode = false;
            SerialFTDI.println("resumed");
        } else {
            delay(100);
            return;
        }
    }

    uint32_t tStart = micros();

    uint16_t potRaw = adcBuffer[0];
    uint16_t ldrRaw = adcBuffer[1];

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
    SerialFTDI.print(" mV), Dist:");
    if (distanceValid) {
        SerialFTDI.print(lastDistanceCm, 2);
        SerialFTDI.print(" cm");
    } else {
        SerialFTDI.print("out_of_range");
    }
    SerialFTDI.print(", response:");
    SerialFTDI.print(responseUs);
    SerialFTDI.println(" us");

    delay(200);
}
