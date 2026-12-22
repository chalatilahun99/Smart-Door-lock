# Smart-Door-lock
Smart door lock for Arduino Mega: RFID card + PIN, forced-door alarm, growing lockout and ESP32 phone alerts. Includes a browser simulation. Code compiles; not yet tested on hardware.
# Smart Door Lock

A two-step door lock: you need both an RFID card and a PIN.

## Live simulation
👉 https://chalatilahun99.github.io/Smart-Door-lock/

This runs in the browser and imitates the lock. It is not the real hardware.

## Try it
1. Click **Tap my card**.
2. Press **1 2 3 4**, then **#**. The door unlocks.
3. Wait 5 seconds. It locks again.
4. Click **Open door** while locked to set off the alarm.
5. Fail 3 times to see the lockout.

## How the real lock works
- The RFID reader reads the card.
- The keypad takes the PIN.
- An Arduino Mega checks both and moves a servo motor.
- A door sensor detects a forced door.
- An ESP32 sends a phone alert over Wi-Fi.

## Files
| File | Purpose |
|---|---|
| `main.cpp` | Lock code for Arduino Mega |
| `platformio.ini` | Project settings and libraries |
| `phone_alert.ino` | Phone alert code for ESP32 |
| `index.html` | Browser simulation |

## Status
The Arduino Mega code compiles. The system has not yet been tested on hardware.

Built with help from an AI assistant.
