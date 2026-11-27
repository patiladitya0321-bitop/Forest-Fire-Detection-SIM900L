# Real-Time Forest Fire Detection & GSM Telemetry System (Arduino & SIM900L)

An embedded early-warning environmental monitoring node built on the **ATmega328P (Arduino Uno/Nano)** microcontroller to detect forest fires in remote off-grid zones and dispatch immediate **SMS telemetry** and **automated voice call alerts** via a **SIM900L GSM/GPRS transceiver**.

## System Architecture
```text
+-------------------+      INT0 (D2)      +-----------------------+
| IR Flame Sensor   | ------------------> |                       |
+-------------------+                     |                       |
+-------------------+      ADC0 (A0)      |   ATmega328P (MCU)    |      UART (9600 bps)      +-------------------+
| MQ-2 Smoke Sensor | ------------------> |   Embedded C Firmware | ------------------------> | SIM900L GSM Modem |
+-------------------+                     |   - Sensor Fusion     | <------------------------ | - SMS (AT+CMGS)   |
+-------------------+      GPIO (D4)      |   - Debounce Filter   |      AT Responses         | - Call (ATD/ATH)  |
| DHT11 Temp Sensor | ------------------> |   - Cooldown Timer    |                           +-------------------+
+-------------------+                     +-----------------------+
                                                      | GPIO (D8)
                                                      v
                                          +-----------------------+
                                          | Alarm Buzzer / Relay  |
                                          +-----------------------+
