#include <Arduino.h>
#include <SoftwareSerial.h>
#include <DHT.h>

#define FLAME_SENSOR_PIN  2
#define SMOKE_SENSOR_PIN  A0
#define DHT_PIN           4
#define BUZZER_RELAY_PIN  8
#define SIM900_RX_PIN     10
#define SIM900_TX_PIN     11

#define DHT_TYPE          DHT11
#define SMOKE_THRESHOLD   350
#define TEMP_THRESHOLD    45.0f
#define ALERT_COOLDOWN_MS 60000UL

static const char ALERT_PHONE[] = "+91XXXXXXXXXX";

SoftwareSerial sim900(SIM900_RX_PIN, SIM900_TX_PIN);
DHT dht(DHT_PIN, DHT_TYPE);

volatile bool flameInterruptFlag = false;
unsigned long lastAlertTime = 0;

void onFlameDetectedISR(void);
void initGSMModule(void);
void triggerEmergencyAlerts(const char *phoneNumber, const char *smsBody);
bool sendATAndWait(const char *cmd, const char *expectedResp, unsigned long timeoutMs);

void onFlameDetectedISR(void) {
    flameInterruptFlag = true;
}

void setup(void) {
    Serial.begin(9600);
    sim900.begin(9600);
    dht.begin();

    pinMode(FLAME_SENSOR_PIN, INPUT);
    pinMode(SMOKE_SENSOR_PIN, INPUT);
    pinMode(BUZZER_RELAY_PIN, OUTPUT);
    digitalWrite(BUZZER_RELAY_PIN, LOW);

    attachInterrupt(digitalPinToInterrupt(FLAME_SENSOR_PIN), onFlameDetectedISR, FALLING);

    Serial.println("[INIT] Booting Forest Fire Detection Node...");
    initGSMModule();
}

void loop(void) {
    bool flameActive = (digitalRead(FLAME_SENSOR_PIN) == LOW) || flameInterruptFlag;
    int smokeLevel   = analogRead(SMOKE_SENSOR_PIN);
    float tempC      = dht.readTemperature();

    if (isnan(tempC)) {
        tempC = 0.0f;
    }

    bool smokeHigh = (smokeLevel > SMOKE_THRESHOLD);
    bool tempHigh  = (tempC > TEMP_THRESHOLD);

    if (flameActive || (smokeHigh && tempHigh)) {
        delay(150);

        if ((digitalRead(FLAME_SENSOR_PIN) == LOW) || (analogRead(SMOKE_SENSOR_PIN) > SMOKE_THRESHOLD)) {
            digitalWrite(BUZZER_RELAY_PIN, HIGH);

            if (((millis() - lastAlertTime) > ALERT_COOLDOWN_MS) || (lastAlertTime == 0)) {
                char alertMsg[100];
                int tempWhole = (int)tempC;
                int tempDec   = (int)((tempC - tempWhole) * 10);

                snprintf(alertMsg, sizeof(alertMsg),
                         "FOREST FIRE ALERT! Flame: %s | Smoke ADC: %d | Temp: %d.%dC",
                         flameActive ? "DETECTED" : "NO",
                         smokeLevel,
                         tempWhole,
                         tempDec);

                Serial.print("[ALERT] ");
                Serial.println(alertMsg);

                triggerEmergencyAlerts(ALERT_PHONE, alertMsg);
                lastAlertTime = millis();
            }
        }
    } else {
        digitalWrite(BUZZER_RELAY_PIN, LOW);
        flameInterruptFlag = false;
    }

    delay(500);
}

void initGSMModule(void) {
    delay(2000);
    sendATAndWait("AT", "OK", 2000);
    sendATAndWait("AT+CREG?", "+CREG: 0,1", 3000);
    sendATAndWait("AT+CMGF=1", "OK", 2000);
    Serial.println("[GSM] SIM900L Initialized & Registered.");
}

void triggerEmergencyAlerts(const char *phoneNumber, const char *smsBody) {
    char cmdBuffer[40];

    sendATAndWait("AT+CMGF=1", "OK", 1000);

    snprintf(cmdBuffer, sizeof(cmdBuffer), "AT+CMGS=\"%s\"", phoneNumber);
    if (sendATAndWait(cmdBuffer, ">", 2000)) {
        sim900.print(smsBody);
        delay(200);
        sim900.write(26);
        delay(4000);
        Serial.println("[GSM] SMS Dispatched.");
    }

    Serial.println("[GSM] Dialing emergency voice call...");
    snprintf(cmdBuffer, sizeof(cmdBuffer), "ATD%s;", phoneNumber);
    sendATAndWait(cmdBuffer, "OK", 2000);
    delay(20000);

    sendATAndWait("ATH", "OK", 2000);
    Serial.println("[GSM] Call terminated. Alert sequence complete.");
}

bool sendATAndWait(const char *cmd, const char *expectedResp, unsigned long timeoutMs) {
    char respBuf[64] = {0};
    uint8_t idx = 0;
    unsigned long start = millis();

    while (sim900.available()) {
        sim900.read();
    }

    sim900.println(cmd);

    while ((millis() - start) < timeoutMs) {
        while (sim900.available() && idx < (sizeof(respBuf) - 1)) {
            char c = (char)sim900.read();
            respBuf[idx++] = c;
            respBuf[idx] = '\0';
            Serial.write(c);

            if (strstr(respBuf, expectedResp) != NULL) {
                return true;
            }
        }
    }
    return false;
}
