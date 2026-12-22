#include <Arduino.h>

#define PHOTO_PIN 34
#define SAMPLE_SIZE 20

#define THRESHOLD_LOW 3900
#define THRESHOLD_HIGH 4000

int receivedBit = -1;
int lastBit = -1;

unsigned long lastChange = 0;

void setup() {

    Serial.begin(115200);

    pinMode(PHOTO_PIN, INPUT);

    analogReadResolution(12);

    delay(1000);

    Serial.println("VLC RX Phase 2 START");
}

void loop() {

    uint32_t sum = 0;

    for (int i = 0; i < SAMPLE_SIZE; i++) {

        sum += analogRead(PHOTO_PIN);

        delay(5);
    }

    float average = (float)sum / SAMPLE_SIZE;

    // Hysteresis
    if (average < THRESHOLD_LOW) {

        receivedBit = 1;
    }
    else if (average > THRESHOLD_HIGH) {

        receivedBit = 0;
    }

    // Edge Detection
    if (receivedBit != lastBit) {

        unsigned long now = millis();

        unsigned long duration = now - lastChange;

        Serial.printf(
            "ADC=%.1f | RX=%d | ",
            average,
            receivedBit
        );

        if (lastBit != -1) {

            Serial.printf(
                "Duration=%lu ms\n",
                duration
            );
        }
        else {

            Serial.println("Initial State");
        }

        lastChange = now;

        lastBit = receivedBit;
    }
}