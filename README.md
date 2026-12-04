# Quadrapod Prototype

A small 8-servo quadruped robot made from 3D-printed parts. An ESP32 runs it through a PCA9685 servo driver, and you control it from your phone over Wi-Fi. It can stand, lie down, walk forward, turn in place and wave.

![Quadrapod overview](media/overview.png)

## Demo

![Quadrapod walking](media/movement.gif)

▶️ [Full-quality video (MP4)](media/movement.mp4)

## Features

- **Poses:** stand and lay, with smooth ramping between them
- **Trot gait:** diagonal leg pairs move together, and you can change stride, lift and speed while it runs
- **In-place turns:** 90° left or right
- **Wave:** the robot leans back and waves one front leg
- **Web control panel:** the ESP32 runs its own Wi-Fi network, so it doesn't need a router or an app
- **Manual servo sliders:** jog each joint for calibration

## Bill of Materials

| Qty | Part | Cost |
|---|---|---|
| 8 | MG90S metal-gear micro servos | $20 |
| 2 | PCA9685 16-channel servo driver (one is used) | $12 |
| 1 | 5V 10A AC-DC wall adapter + female barrel jack with pigtails | $20 |
| 1 | 3D-printed body and legs | < $5 filament |
| 1 | ESP32 dev board | — |
| — | M2.5 × 12 mm screws, zip ties | — |
| 1 | Mini 10A fuse + holder *(optional, not needed)* | $15 |
| | **Total (without fuse)** | **≈ $57** |

## Hardware

Each leg has **2 degrees of freedom**: a hip servo that swings the leg forward and back, and a shin servo that lifts the foot. Joints are fastened with M2.5 × 12 mm screws, and zip ties hold the servo cables together at the center of the chassis.

<p align="center">
  <img src="media/leg-closeup.png" width="49%" alt="Hip and shin servos">
  <img src="media/shin-closeup.png" width="44%" alt="Shin joint and servo mount">
</p>

### Servo channel map (PCA9685 @ 0x40)

| Channel | Joint | Channel | Joint |
|---|---|---|---|
| 0 | Back-right knee | 4 | Front-right hip |
| 1 | Back-right hip | 5 | Front-right knee |
| 2 | Back-left hip | 6 | Front-left hip |
| 3 | Back-left knee | 7 | Front-left knee |

### Wiring & power

```
5V 10A wall adapter ──► PCA9685 V+ / GND (servo power rail)
ESP32 (USB powered)
  GPIO21 (SDA) ──► PCA9685 SDA
  GPIO22 (SCL) ──► PCA9685 SCL
  3V3          ──► PCA9685 VCC (logic)
  GND          ──► PCA9685 GND   ◄── REQUIRED: common ground
```

> ⚠️ **The ESP32 and PCA9685 must share a ground.** Leaving this connection out cost me a full set of servos (see Week 2).

The robot runs tethered. Servos get power straight from the 5V 10A adapter into the servo driver, and the ESP32 is powered separately over USB.

## Software

The firmware is in [`firmware/QuadrupedTest/QuadrupedTest.ino`](firmware/QuadrupedTest/QuadrupedTest.ino).

**Libraries:** `Adafruit PWM Servo Driver Library` (from the Arduino Library Manager). `WiFi`, `WebServer` and `Wire` come with the ESP32 core.

### Usage

1. Flash the sketch to the ESP32 from the Arduino IDE.
2. Turn on servo power, then connect to the Wi-Fi network **`QuadrupedTest`** (password `servo123`).
3. Open **http://192.168.4.1** in a browser.

### Control panel

| Control | What it does |
|---|---|
| Walk Fwd / STOP | Starts or stops the trot gait |
| Left 90° / Right 90° | Turns in place for `turnCycles` gait cycles |
| Stand / Lay / Wave | Moves into a pose or plays the wave animation |
| Gait sliders | `stride` (0–40°), `lift` (0–50°), `period` (300–2000 ms), `turnCycles` (1–12) |
| Servo sliders | Jog any channel from 10° to 170° (stops walking) |

HTTP endpoints: `/walk?on=1|0`, `/turn?dir=l|r`, `/pose?n=stand|lay`, `/wave`, `/params?stride=&lift=&period=&turnCycles=`, `/set?ch=&a=`, `/state`.

### How the gait works

- Each leg follows a looping cycle. For the first half (**swing**), the hip sweeps forward from `-stride` to `+stride` and the knee lifts along a `sin` curve. For the second half (**stance**), the hip sweeps back with the foot planted.
- Diagonal pairs share a phase: front-right and back-left at 0, front-left and back-right at 0.5. Two legs are always on the ground.
- To **turn**, the hip motion on one side is reversed, so the two sides push in opposite directions and the robot rotates in place.
- The control loop updates every 20 ms. Pose changes ramp by up to 3° per tick so the servos don't snap.

## Build Log

### Week 1: CAD Prototyping
Week one started with a sketch on paper and some inspiration. Over the week I designed and tested a 3D-printed leg prototype, which had two problems:
1. **The shin servo mount couldn't fit the servo's cable.** I fixed it by changing the mount from a full enclosure to an open one.
2. **The servo horn mount had too much wiggle room.** I re-measured the horn and updated the CAD sketch.

With those fixes, the leg design was done. The open shin servo mount from the first fix is shown in the shin close-up under [Hardware](#hardware).

### Week 2: Assembling and Failing
I started week two with high hopes. I printed all four legs, mounted the servos and wanted to see the robot walk. It failed badly: when I wired it up and turned it on, the servos jerked uncontrollably and were ruined.

I had **miswired the ground between the servo controller and the ESP32**. Without a shared electrical reference, the controller sent bad signals and too much power to the servos. Assembly had problems too: some fasteners wouldn't go all the way into the spline shaft, and the servo horns still wiggled.

### Week 3: Power Sources
With the electrical failure in mind, I researched the best way to power the robot over a tether. I settled on a **5V 10A wall adapter with a female connector and wire pigtails**, wired straight into the servo controller for servo power, with the ESP32 powered separately over USB. I ordered the parts and started testing.

### Week 4: Programming
With the new 5V 10A adapter set up, the quadrapod started coming to life.
1. **Calibration:** I found the center (90°) position of every hip and knee joint.
2. **Poses:** I coordinated all four legs to stand and lie down, and both worked well.
3. **Walking:** Walking needs two legs moving at a time, and each shin has to clear the ground. I built a rough prototype in the Arduino IDE, and after some trial and error with stride length and speed, the robot walked forward.
4. **Turning:** With the leg-lift mechanic already working, an in-place turn was easy to add.

See the walking demo under [Demo](#demo).

## Status & Takeaways

The **tethered version is complete**. I had hoped to build an untethered version, but I've decided to move on to new projects.

This project taught me a lot about:
- **Electrical circuits:** common grounds and the difference between logic power and servo power
- **Managing voltage and current** for a bank of servos
- **CAD and tolerances:** designing around real part dimensions and fit
- **Mechanical movement:** gait timing, leg phasing and ground clearance
