# SmartCare, Wearable Health Monitoring System

> BSc Computer Engineering | 6th Semester | Embedded Systems Design  
> University of Engineering & Technology Taxila | Batch 23-CP

---

## Overview

SmartCare is a real-time wearable health monitoring system designed for elderly patients. It detects falls and monitors heart rate using embedded sensors, pushes data to Firebase Realtime Database over WiFi, and displays it on a live web-based dashboard accessible from anywhere. Caretakers can also remotely trigger an alert LED on the device.

---

## System Architecture

```
ESP8266 + Sensors → WiFi → Firebase Realtime DB → Web Dashboard
                                    ↑
                         Dashboard LED Toggle (remote control)
```

---

## Hardware

| Component | Role |
|-----------|------|
| ESP8266 (NodeMCU) | Microcontroller + WiFi |
| MPU-6050 | Accelerometer + Gyroscope (fall detection) |
| KY-039 | Pulse sensor (heart rate) |
| Red LED (D6) | Alert indicator / remote trigger |
| Green LED (D7) | Normal status |
| Buzzer (D8) | Audible fall alarm |

---

## Firebase Database Structure

```
/smartcare
    /heartrate    ← int, BPM value pushed by ESP8266
    /fall         ← bool, true when fall confirmed
    /led          ← bool, written by dashboard to control RED LED remotely
```

---

## Features

- **Fall Detection** — 3-stage algorithm: free fall → impact → lying still
- **Heart Rate Monitoring** — BPM calculated on-device via peak detection on KY-039 analog signal
- **Live Dashboard** — Real-time BPM display, fall alert banner, connection status
- **Remote LED Trigger** — Caretaker toggles RED LED on device from dashboard
- **Firebase Hosting** — Dashboard deployed and accessible from any browser

---

## Project Structure

```
ESD-Semester-Project/
├── Dashboard/
│   └── index.html          # Web dashboard (Firebase Hosting entry point)
├── esd_project/
│   └── esd_project.ino     # ESP8266 firmware
├── .github/workflows/      # Auto-deploy on push to main
├── firebase.json
├── database.rules.json
└── .firebaserc
```

---

## Setup & Deployment

### Firmware
1. Install Arduino libraries: `ESP8266WiFi`, `MPU6050_tockn`, `FirebaseESP8266` (by Mobizt)
2. Update `ssid` and `password` in `esd_project.ino`
3. Flash to ESP8266 via Arduino IDE

### Dashboard
```bash
# Test locally
firebase serve

# Deploy live
firebase deploy
```

To check the dashboard, you can visit, Link after Deployment: https://smart-care-b9ed3.web.app/

---

## Team

| Name | Role |
|------|------|
| Raja Rayyan Ameer (23-CP-25) | Firmware, Firebase, Dashboard, Hardware |
| Umama Hanif (23-CP-19) | Hardware |
| Malik Shahzar Mehmood (23-CP-37) | Hardware |

---

## Course

**Embedded Systems Design** University of Engineering & Technology, Taxila