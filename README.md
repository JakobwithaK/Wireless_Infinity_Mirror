# Wireless_Infinity_Mirror
<img width="400" height="225" alt="short" src="https://github.com/user-attachments/assets/a4298c03-1d50-43c3-9882-7a904175b74e" />

## Overview
A small, battery powered infinity mirror built around the nrf52840 microcontroller, controllable via a BLE mobile app. It contains WS2812B RGB LEDs with multiple display modes including live audio reactivity

## Features
- Mobile Control: Custom Android app built with MIT App Inventor
- Low Power: Optimized power consumption allows over 24 hours of continuous use. recharges via USB-C.
- Smart Logic: Set custom sleep timers, default startup modes, and automatic pattern rotation.
- BLE: using the pro micro's chip antenna and Zephyr BLE to enable Bluetooth connection.
- Sound Reactive: Real-time volume visualization using a PDM microphone.
- Compact Design: Custom 3D-printed circular housing with integrated diffuser.

## Hardware 
| Component | Description |
| :--- | :--- |
| **Main Board** | nrf52840 Pro Micro |
| **LED strip** | WS2812B strip. 7 LEDs with 30/m or 15 with 60/m |
| **Battery** | 1000mAh LiPo pouch with built in battery protection circuit |
| **Microphone** | mp34dt01 PDM microphone | 
| **Case** | 2 peice 3D printed circular case + optional diffuser ring |
| **Mirrors** | 3 inch mirror, one-way mirror film + 3 inch acrylic disk |
| **Switch** | SS12D00, 1P2T Power switch. |
| **Extras** | wires to connect modules, (optional) jst battery connector |

## Software
Built on Zephyr RTOS version 4.4. Custom device tree edits were used to integrate the WS2812B LED strip and PDM microphone. The firmware utilizes Bluetooth Low Energy (BLE) with custom GATT services for mobile communication, Non-Volatile Storage (NVS) to save user preferences, and multiple power management functions to reduce power consumption. The device auto shuts off below 3.1V battery charge to protect the battery.

MIT App Inventor App
MIT app inventor allowed me to quickly create and android app to connect and control various functions of the Infinity Mirror.
Users can change brightness, color, and speed of most modes. 
Users can change mode, view battery percentage, shut the device off, or set defaults that will be stored in non volatile memory.

<img width="300" height="700" alt="app" src="https://github.com/user-attachments/assets/80f09a5e-b4a9-4faa-a21a-e69f5dca50eb" />


## Connection Diagram
![Connection Diagram](img/Connection_Diagram.jpg)


## Modes
Here is a video showcasing a few of the modes:
https://github.com/user-attachments/assets/33795a50-26e1-4a9e-8bb8-28e799b64263


List of available modes:
- Rainbow Fade: Slowly fades through all the colors.
- Smooth Comet: A comet that spins around the outside of the circle with a fading trail.
- Rainbow Comet: Multicolor comet.
- Rainbow sparkle: LEDs randomly "sparkle" and fade between colors.
- Color comet: comet that changes color each loop.
- Marquee: spinning marquee like design with every other LED off.
- Bug random: LEDs light up and turn off at random
- Volor crash: User can select 2 colors. Each color spins as a comet at different speeds. When the colors meet they combine.
- Rain drop: Simulates rain randomly sliding down each side of the circle.
- Lava lamp: Randomly Fading lava lamp.
- Batt display: Displays the battery level by using each LED as a percentage.
- Volume display: Uses the build in microphone to convert volume to brightness with dampening and smooth fadeout. 

Extra Non User modes that are triggered momentarily:
- BLE connected: Blue circle blinking, then filling up motion
- BLE disconnected: Red circle depleting motion, then blinking.


## Future Goals:
Keyword spotting using edge impulse to allow turning on the Infinity Mirror with audio commands.
Improve 3d printed case.

