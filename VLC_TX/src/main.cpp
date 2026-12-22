#include <Arduino.h>

#define LED_PIN 18
#define BIT_TIME 2000

void setup() {

    Serial.begin(115200);

    pinMode(LED_PIN, OUTPUT);

    digitalWrite(LED_PIN, LOW);

    Serial.println("VLC TX START");
}

void loop() {

    digitalWrite(LED_PIN, HIGH);
    Serial.println("TX = 1 | LED ON");

    delay(BIT_TIME);

    digitalWrite(LED_PIN, LOW);
    Serial.println("TX = 0 | LED OFF");

    delay(BIT_TIME);
}