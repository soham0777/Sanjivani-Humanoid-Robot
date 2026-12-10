<div align="center">

# 🤖 SANJIVANI: an expressive robot head for autism-support research

**An InMoov-based 3D-printed head with an ESP32 brain: four servos, live WebSocket control, and a current sensor that slows the neck when a servo starts to stall.**

[![ESP32](https://img.shields.io/badge/ESP32-Arduino_C++-E7352C?style=for-the-badge&logo=espressif&logoColor=white)](software/code/)
[![Control](https://img.shields.io/badge/Control-WebSocket_:81_+_HTTP-0A66C2?style=for-the-badge)](#-talking-to-the-robot)
[![Mechanics](https://img.shields.io/badge/Mechanics-EZ--InMoov_head,_41_STL-6DB33F?style=for-the-badge)](hardware/3D_Files/)
[![Simulation](https://img.shields.io/badge/Simulation-Python-3776AB?style=for-the-badge&logo=python&logoColor=white)](software/simulation/)

<img src="docs/media/expressions.gif" width="95%" alt="Animated face cycling through the firmware's six expressions while a plot traces head and eye angles; in the second half the head moves at one third speed under the current limit"/>

<sub>The firmware's six expression presets, played with its own motion rules (<a href="software/simulation/expression_sim.py"><code>software/simulation/expression_sim.py</code></a>). The red half replays them with the high-current flag on. This is an animation of the logic, not footage.</sub>

</div>

---

## 🧭 At a glance

| | |
|---|---|
| **Purpose** | A robot face for human–robot interaction research and autism-support sessions: it can look at a person, react, and "talk" with its jaw |
| **Controller** | ESP32. HTTP server on port 80, WebSocket server on port 81, fallback Wi-Fi access point |
| **Degrees of freedom** | 4 servos: eyes up/down (GPIO 12), eyes left/right (13), jaw (33), head yaw (32) |
| **Safety** | Current sensor on GPIO 34. Above 2.0 A the neck slows to a third; above 2.5 A every servo freezes where it is |
| **Mechanics** | 41 STL parts of the EZ-InMoov Robot Head (see [credits](#-credits)) |
| **Recognition** | DIPEX 2026 State Finalist, SPACE 2K25 2nd Runner-Up, e-Yantra Special Category (as listed by the team) |

## 📍 Project status (December 2026)

| Part | Status | Where |
|---|---|---|
| Mechanical | 41 printable parts for skull, jaw, neck and eyes | [`hardware/3D_Files/`](hardware/3D_Files/) |
| ESP32 firmware | complete: 4 servos, WebSocket and HTTP control, expressions, stall protection, fallback access point | [`software/code/SANJIVANI ROBOT HEAD.c`](software/code/) (Arduino C++; rename to `.ino` to open in the IDE) |
| Host vision and speech (OpenCV face tracking) | described in the project report; **not published yet**: `SANJIVANI ROBOT CONTROL.py` is an empty placeholder | – |
| Motion simulation | the firmware's presets and motion rules, animated | [`software/simulation/`](software/simulation/) |
| Reports | project report, brief and presentation | [`research/`](research/) |

## 🏗️ Architecture

```mermaid
flowchart TB
    subgraph Host["Host PC (vision code not yet published)"]
        CAM[Camera] --> CV[OpenCV face tracking]
        CV --> MAP["pixel → servo angle"]
    end
    subgraph ESP["ESP32 firmware"]
        WS["WebSocket :81<br/>JSON commands"] --> SET["setTargetPosition()<br/>clamp to safe range"]
        HTTP["HTTP :80<br/>/move /expression /status"] --> SET
        SET --> UPD["every 16 ms:<br/>current += 0.4 × (target − current)"]
        CUR["current sensor GPIO 34<br/>checked every 1 s"] --> LIM{"> 2.0 A?"}
        LIM -->|yes: slow the head| UPD
    end
    MAP -->|Wi-Fi| WS
    UPD --> S1[Eyes up/down] & S2[Eyes left/right] & S3[Jaw] & S4[Head yaw]
```

<details>
<summary>Our original system diagram (host PC, Wi-Fi link, ESP32, servos, power management)</summary>
<p align="center"><img src="docs/media/architecture.png" width="70%" alt="System diagram: host computer with OpenCV face tracking, speech recognition and a Tkinter dashboard sends JSON over a WebSocket on Wi-Fi to the ESP32, which drives the head, eye and jaw servos and reads a current sensor for safety cut-off"></p>
</details>

## ⚙️ How the motion works

Every servo has a **target** (where it should go) and a **current** angle (where it is). Commands only change targets. A 16 ms loop moves each servo 40% of the remaining distance, which gives the smooth, eased motion in the animation.

| Servo | Safe range | Extra rule |
|---|---|---|
| Eyes up/down | 30° – 150° | none: settles in about 0.1 s |
| Eyes left/right | 20° – 160° | none |
| Head yaw | 15° – 165° | step capped at 4° before smoothing, so at most **100 °/s**; under the current limit **33 °/s** |
| Jaw | 60° – 120° | continuous-rotation servo: driven for 300 ms in the commanded direction, then stopped |

What the numbers mean in practice:

- **The eyes lead and the head follows.** The eyes reach a new target within about six loops (0.1 s) while the neck is capped, so a gaze shift looks like a person's: eyes first, then the head.
- **Two-stage stall protection.** Every second the ESP32 averages 10 current readings. Above **2.0 A** the head slows to a third. Above **2.5 A** every target is set to the servo's present angle, so all motion stops before a gear strips. (Until December 2026 the freeze was skipped when the robot was already in the slowed state, which is the usual path to 2.5 A; that is fixed.) Back at or below 2.0 A, full speed returns.

```mermaid
stateDiagram-v2
    [*] --> Normal
    Normal --> Slowed: current > 2.0 A
    Normal --> Frozen: current > 2.5 A
    Slowed --> Frozen: current > 2.5 A
    Slowed --> Normal: current ≤ 2.0 A
    Frozen --> Normal: current ≤ 2.0 A
    note right of Frozen: targets = present angles
```

### The six expressions

| Expression | Head | Eyes up/down | Eyes left/right | Jaw |
|---|---|---|---|---|
| neutral | 90° | 90° | 90° | stop |
| happy | 80° | 70° | – | open (100) |
| surprised | 90° | 35° | – | open wide (120) |
| thinking | 75° | 55° | 65° | open (100) |
| sad | 105° | 130° | – | close (80) |
| angry | 70° | 45° | – | close (70) |

## 📡 Talking to the robot

**WebSocket** (`ws://<robot-ip>:81`), JSON messages:

```json
{"command": "move", "part": "head", "angle": 120}
{"command": "expression", "expression": "surprised"}
{"command": "center"}
{"command": "power_boost", "enable": true}
```

After each command the robot broadcasts a status message (`"type": "status"`) with the current draw, whether motion is limited, and every servo's angle. It also sends that status every 500 ms.

**HTTP** (port 80) for quick tests from a browser: `/move?part=head&angle=120`, `/expression?name=happy`, `/status`, `/testall`, `/powertest`, `/torqueboost`.

If the configured Wi-Fi network is not found, the ESP32 starts its own access point instead.

## 🚀 Build and run

1. Print the parts in [`hardware/3D_Files/`](hardware/3D_Files/) (PLA or PETG, 0.2 mm layers).
2. In the Arduino IDE install **ESP32Servo**, **WebSockets** (Markus Sattler) and **ArduinoJson 6.x**.
3. Copy `software/code/SANJIVANI ROBOT HEAD.c` into a sketch folder as an `.ino` file and set your Wi-Fi network at the top of the file.
4. Board: **ESP32 Dev Module**, then Upload. The Serial Monitor (115200 baud) prints the robot's IP address.
5. Open `http://<robot-ip>/` or send WebSocket commands as above.

See the motion without any hardware:

```bash
pip install numpy matplotlib pillow
python software/simulation/expression_sim.py --check   # asserts the head speed limits
python software/simulation/expression_sim.py           # writes docs/media/expressions.gif
```

## 🔩 Hardware

| Component | Used for |
|---|---|
| ESP32-WROOM-32 | servo PWM, Wi-Fi, WebSocket and HTTP servers |
| Servos | eyes up/down and left/right: MG90S / MG996R; head yaw: MG996R / MG946R; jaw: continuous rotation |
| ACS712 (20 A) current sensor on GPIO 34 | stall detection |
| IRFZ44N MOSFET switched by GPIO 25 | switches the 5 V servo bus (the "power boost") |
| 5 V, 5 A external supply | servo bus, common ground with the ESP32 |
| Camera (host side) | face-tracking input |

<p align="center"><img src="docs/media/circuit.png" width="90%" alt="Circuit: 5 V 5 A supply through an ACS712 20 A current sensor and an IRFZ44N MOSFET to the servo bus; ESP32 GPIO 12, 13, 32 and 33 drive the eye, head and jaw servos, GPIO 34 reads the current sensor and GPIO 25 switches the MOSFET; all grounds common"></p>
<p align="center"><sub>Our wiring diagram. The pin numbers match the firmware.</sub></p>

## 📁 Repository layout

```
Sanjivani-Humanoid-Robot/
├── hardware/3D_Files/          ← 41 STL parts (EZ-InMoov head)
├── software/
│   ├── code/
│   │   ├── SANJIVANI ROBOT HEAD.c      ← ESP32 firmware (Arduino C++)
│   │   ├── SANJIVANI ROBOT CONTROL.py  ← host vision code: placeholder, not yet published
│   │   └── env.txt                     ← host environment notes
│   └── simulation/expression_sim.py    ← motion animation from the firmware's rules
├── docs/media/                 ← animation
├── research/                   ← project report, brief, presentation (PDF)
└── presentation.pptx
```

## 🙏 Credits

- **Mechanical design:** the STL parts are the [EZ-InMoov Robot Head](https://www.printables.com/model/516327-ez-inmoov-robot-head), a remix of **Gaël Langevin's [InMoov](https://inmoov.fr/head-3/)** head. Those parts stay under their original licence; check the listing. The MIT licence in this repository covers the firmware, simulation and documentation only.
- **Firmware, electronics, integration and research:** Soham Kadu ([@soham0777](https://github.com/soham0777)), with the NextGen Robotics Club and the Tinkerers' Lab, Sanjivani University.
