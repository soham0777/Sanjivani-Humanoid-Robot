# SANJIVANI — AI-Enabled Humanoid Robotics Platform

[![Platform: ESP32](https://img.shields.io/badge/Platform-ESP32-blue.svg)](https://www.espressif.com/)
[![Firmware: C++ / FreeRTOS](https://img.shields.io/badge/Firmware-C%2B%2B%20%2F%20FreeRTOS-orange.svg)](software/)
[![Hardware: 3D Printed FDM](https://img.shields.io/badge/Hardware-3D%20Printed%20PETG%2FPLA-green.svg)](hardware/)
[![Recognition: DIPEX-2026 State Finalist](https://img.shields.io/badge/DIPEX--2026-State%20Finalist%20(Top%2030)-gold.svg)](research/Project_Report.pdf)
[![Award: e-Yantra Special Category](https://img.shields.io/badge/e--Yantra-Special%20Category%20Winner-brightgreen.svg)]()
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

> **SANJIVANI** is an open-source, modular humanoid robotics platform engineered for human–robot interaction (HRI), assistive autism therapy support, and robotics education. Built with a 3D-printed modular chassis, ESP32 microcontroller, WebSocket communication bridge, and an AI-driven computer vision pipeline for independent gaze tracking and emotion recognition.

---

## 🏆 Key Recognitions
- **State Finalist (Top 30 in Maharashtra), DIPEX-2026:** Open Innovation Track ([Project Report](research/Project_Report.pdf)).
- **2nd Runner-Up (National Level), SPACE 2K25:** Recognized for emotion-aware assistive robotics.
- **Special Category Winner, e-Yantra Hackathon:** D.Y. Patil College, Mumbai; completed 4 sprint stages at e-Yantra IIT Bombay.

---

## ⚡ Core Engineering Highlights

### 1. Independent Eye Articulation & Gaze Tracking
Unlike standard educational robots that rotate the entire head assembly to look at a user, SANJIVANI decouples eye kinematics from neck movement:
- **Independent 2-DOF Eye Movement:** Dedicated pitch (Eye UD) and yaw (Eye LR) servo linkages allow human-like saccadic gaze shifts.
- **Facial Landmark Mapping:** Python OpenCV pipeline extracts user facial centroids and transforms coordinates into servo angular targets sent via WebSockets.

### 2. Smart Active Power Management & Stall Protection
- Continuous analog current monitoring via pin `GPIO 34`.
- Closed-loop firmware dynamically detects high-torque stalls and triggers automatic torque relief to protect servo gears and prevent thermal runaway.
- Controllable power boost stage on `GPIO 25`.

### 3. Low-Latency WebSocket Communication Bridge
- Microcontroller runs an asynchronous `WebSocketsServer` on ESP32 (`software/code/SANJIVANI ROBOT HEAD.c`).
- Receives serialized JSON packets containing multi-servo positional commands, delivering low-latency response times suitable for interactive conversations.

---

## 🏗️ System Architecture

```
+-----------------------------------------------------------+
|                     HOST AI PIPELINE                      |
|  - Real-Time Face Detection & Emotion Recognition (OpenCV) |
|  - Speech Recognition (STT) & Text-to-Speech (TTS) Engine  |
|  - Kinematic Coordinate Mapping (Pixel -> Servo Angles)    |
+-----------------------------+-----------------------------+
                              |
                     WebSocket / WiFi (JSON)
                              |
                              v
+-----------------------------------------------------------+
|                   ESP32 EMBEDDED CONTROLLER               |
|  - WebSocketsServer / ArduinoJson Parser                  |
|  - Active Current Sensing (GPIO 34) & Safety Watchdog     |
|  - Multitasking PWM Waveform Generation (ESP32Servo)      |
+-----------------------------+-----------------------------+
                              |
               +--------------+--------------+
               |                             |
               v                             v
      [SERVO ACTUATION]              [POWER & SAFETY]
   - Eye Pitch (GPIO 12)          - Power Boost (GPIO 25)
   - Eye Yaw   (GPIO 13)          - Current Feedback (GPIO 34)
   - Jaw Piston (GPIO 33)         - 5V Regulated Bus
   - Head Yaw  (GPIO 32)
```

---

## 📁 Repository Structure

```
Sanjivani-Humanoid-Robot/
├── hardware/
│   └── 3D_Files/              # 40+ STL CAD models for complete head, jaw, and neck assembly
│       ├── eyeballcamerapupil.stl
│       ├── eyeballv2.stl
│       ├── jawv5.stl
│       ├── neckv3.stl
│       ├── skullservosupportv2.stl
│       └── ...
├── software/
│   └── code/
│       ├── SANJIVANI ROBOT HEAD.c     # ESP32 C++ firmware with WebSockets & current monitoring
│       ├── SANJIVANI ROBOT CONTROL.py # Host AI vision and speech bridge script
│       └── env.txt                    # Python environment setup notes
├── research/
│   ├── Project_Report.pdf     # Full 11-page DIPEX-2026 technical report
│   ├── project-brief.pdf      # Executive summary brief
│   └── presentation.pdf       # Technical presentation deck
├── presentation.pptx          # Editable competition deck
└── README.md                  # System documentation
```

---

## 🔧 Hardware & Bill of Materials

| Component | Specification | Purpose |
| :--- | :--- | :--- |
| **Microcontroller** | ESP32-WROOM-32 | Central kinematics controller & WebSocket server |
| **Servo Actuators** | SG90 / MG90S Metal Gear | 4-DOF: Eye UD (12), Eye LR (13), Jaw (33), Head (32) |
| **Current Sensor** | Analog Shunt / Hall Sensor | Stall detection and servo burnout prevention |
| **Mechanical Chassis** | 3D-Printed PETG / PLA (0.2mm layer) | 40+ modular snap-fit and bolted components |
| **Camera** | USB 720p / OV2640 | Real-time face tracking and emotion input |
| **Power Supply** | 5V / 4A DC Regulated Bus | High-surge power delivery for simultaneous actuation |

---

## 🚀 Getting Started

### 1. Firmware Flashing (ESP32)
1. Open [`software/code/SANJIVANI ROBOT HEAD.c`](software/code/SANJIVANI%20ROBOT%20HEAD.c) in Arduino IDE or PlatformIO.
2. Install dependencies via Library Manager:
   - `ESP32Servo`
   - `WebSocketsServer`
   - `ArduinoJson` (v6.x)
3. Configure your local WiFi SSID and Password in the firmware.
4. Select `ESP32 Dev Module` and flash to board.

### 2. Software Control Pipeline (Host PC)
```bash
# Clone the repository
git clone https://github.com/soham0777/Sanjivani-Humanoid-Robot.git
cd Sanjivani-Humanoid-Robot/software/code

# Setup virtual environment
python -m venv robot_env
source robot_env/bin/activate   # On Windows: robot_env\Scripts\activate

# Install requirements
pip install opencv-python websocket-client numpy
```

---

## 🤝 Authors & Leadership
- **Soham Kadu** ([@soham0777](https://github.com/soham0777)) — Project Lead, Embedded Firmware, CAD Design & Systems Integration.
- **Sanjivani University** — School of Engineering & Technology, NextGen Robotics Club & Sanjivani Tinkerers' Lab.

---

## 📄 License
This project is open-source under the [MIT License](LICENSE).
