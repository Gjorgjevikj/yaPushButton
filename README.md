# yaPushButton

**Y**et **A**nother **Push** **Button** library for Arduino.

Reading a push button looks simple, but a real button *bounces*: for a few milliseconds after it is pressed or released it switches on and off many times, so a naive sketch sees several presses. yaPushButton filters that out (debouncing) and adds the things you usually need on top of it:

- Press and release events (`BUTTON_PRESSED` / `BUTTON_RELEASED`)
- Active low (button to GND, the default) or active high buttons
- **Autorepeat**: a callback function is called on the press and then repeatedly while the button is held down, like a key on a keyboard
- Autorepeat that switches to a **second, faster speed**, or that **gradually accelerates**, when the button is held longer - handy for setting a value with + / - buttons
- How long the button has been held down
- Header only, no interrupts or timers used, works on any board (AVR, ESP8266, ESP32, STM32, RP2040, ...)

## Contents
- [Installation](#installation)
- [Wiring](#wiring)
- [Quick start](#quick-start)
- [How debouncing works](#how-debouncing-works)
- [Choosing a class](#choosing-a-class)
- [API summary](#api-summary)
- [Autorepeat timing](#autorepeat-timing)
- [Examples](#examples)
- [Tests](#tests)
- [Limitations](#limitations)
- [Changes in 1.0.0](#changes-in-100)
- [License](#license)

## Installation

1. Download the repository as a ZIP (**Code → Download ZIP**) and in the Arduino IDE use **Sketch → Include Library → Add .ZIP Library...**,
2. or clone it into your `Documents/Arduino/libraries/` folder: `git clone https://github.com/Gjorgjevikj/yaPushButton`

Then restart the IDE. The examples appear under **File → Examples → yaPushButton**.

## Wiring

| Button type | Wiring | Declare as |
|---|---|---|
| Active low (default) | button between the pin and **GND**; the internal pull-up is used, no resistor needed | `PushButton<> b(pin);` |
| Active high | button between the pin and **VCC** (3.3 V or 5 V, as the board); needs a pull-down resistor (e.g. 10 kΩ from the pin to GND). On boards that have an internal pull-down (ESP32, STM32, ...) it is used automatically | `PushButton<true> b(pin);` |

Active low is the simplest: just a button between a pin and GND.

## Quick start

```cpp
#include <yaPushButton.h>

PushButton<> button(2);       // active low button on pin 2 (to GND), 50 ms debounce

void setup()
{
  Serial.begin(9600);
  button.init();              // sets the pin mode - call it in setup()
}

void loop()
{
  switch (button.stateChanged())   // call it often: every pass through loop()
  {
    case BUTTON_PRESSED:  Serial.println("pressed");  break;
    case BUTTON_RELEASED: Serial.println("released"); break;
    default: break;
  }
}
```

With autorepeat, a function is called for you:

```cpp
#include <yaPushButton.h>

int value = 0;
void increment() { value++; Serial.println(value); }

PushButtonAutoRepeat<> plus(3, increment);   // pin 3, calls increment() on press and while held

void setup() { Serial.begin(9600); plus.init(); }
void loop()  { plus.handle(); }              // call it often: it calls increment() when needed
```

## How debouncing works

When a change of the pin is spotted, the library waits for the debounce delay (50 ms by default) and then reads the pin once more. The change is accepted only if the new state is still there; bouncing in between is ignored. So:

- a press (or release) is reported `DebounceDelay` milliseconds after it happens,
- a press shorter than `DebounceDelay` is ignored - a long delay (e.g. 500 ms) can be used to react only to a button that is still held after that time,
- a short glitch while the button is held (or released) is ignored.

`isPressed()` returns the raw pin state (not debounced); `isDown()` returns the debounced state. `stateChanged()`, `isDown()`, `heldDown()` and `handle()` share the same debounced state, so they can all be used on the same button, in any order.

## Choosing a class

| Class | Use it for |
|---|---|
| `PushButton` | Press / release events, debounced state |
| `PushButtonAutoRepeat` | A callback on the press, then repeated at a fixed rate while the button is held |
| `PushButton2SpeedAutoRepeat` | Like above, but switches to a faster rate after the button is held longer |
| `PushButtonAutoAcceleratedRepeat` | Like above, but the rate increases gradually, up to a limit |

Each class adds to the one before it (`PushButtonAutoRepeat` is a `PushButton`, ...), so all functions of `PushButton` work on all of them. All are templates: `<>` is an active low button, `<true>` an active high one.

## API summary

All times are in milliseconds. Parameters with defaults can be left out (from the right).

**PushButton**

| Call | What it does |
|---|---|
| `PushButton<> b(Pin, DebounceDelay = 50);` | Create a button |
| `b.init();` | Set the pin mode. Call it in `setup()` |
| `b.stateChanged()` | `BUTTON_PRESSED` or `BUTTON_RELEASED` once per (debounced) change, otherwise `BUTTON_NOCHANGE` |
| `b.isDown()` | Is the button pressed (debounced) |
| `b.isPressed()` | Is the button pressed right now (raw pin state, not debounced) |
| `b.setDebounceDelay(ms);` / `b.getDebounceDelay()` | Change / read the debounce delay |

**PushButtonAutoRepeat** - everything above, plus

| Call | What it does |
|---|---|
| `PushButtonAutoRepeat<> b(Pin, Callback = NULL, RepeatDelay = 500, AutoRepeatingPeriod = 200, DebounceDelay = 50);` | Create a button that calls `Callback()` on the press, then after `RepeatDelay` every `AutoRepeatingPeriod` |
| `b.handle();` | Call it in every pass through `loop()`: it calls the callback when needed |
| `b.registerKeyPressCallback(func);` | Set or change the callback (`void func()`); without one `handle()` does nothing |
| `b.heldDown()` | For how long the button has been held down (0 if it is not pressed) |
| `b.setRepeatDelay(ms);` / `b.getRepeatDelay()` | Delay before autorepeat starts |
| `b.setRepeatPeriod(ms);` / `b.getRepeatPeriod()` | Autorepeat period |

**PushButton2SpeedAutoRepeat** - everything of `PushButtonAutoRepeat`, plus

| Call | What it does |
|---|---|
| `PushButton2SpeedAutoRepeat<> b(Pin, Callback = NULL, RepeatDelay = 500, AutoRepeatingPeriod = 200, RepeatDelayAcc = 2000, RepeatPeriodAcc = 50, DebounceDelay = 50);` | After the button is held for `RepeatDelayAcc`, repeat every `RepeatPeriodAcc` |
| `b.setRepeatAccelerateDelay(ms);` / `b.getRepeatAccelerateDelay()` | When the faster speed starts |
| `b.setRepeatPeriodAcc(ms);` / `b.getRepeatPeriodAcc()` | The faster period |

**PushButtonAutoAcceleratedRepeat** - everything of `PushButtonAutoRepeat`, plus

| Call | What it does |
|---|---|
| `PushButtonAutoAcceleratedRepeat<> b(Pin, Callback = NULL, RepeatDelay = 500, AutoRepeatingPeriod = 200, RepeatDelayAcc = 2000, RepeatAcc = 10, RepeatMinPeriod = 20, DebounceDelay = 50);` | After the button is held for `RepeatDelayAcc`, each repeat comes `RepeatAcc` ms sooner, down to `RepeatMinPeriod` |
| `b.setRepeatAccelerateDelay(ms);` / `b.getRepeatAccelerateDelay()` | When the acceleration starts |
| `b.setRepeatAcc(ms);` / `b.getRepeatAcc()` | By how much the period is shortened on each repeat |
| `b.setRepeatMinPeriod(ms);` / `b.getRepeatMinPeriod()` | The shortest period (the highest speed) |

Version macros: `YAPUSHBUTTON_VERSION` (`"1.0.0"`), `YAPUSHBUTTON_VERSION_MAJOR`, `_MINOR`, `_PATCH`.

Full reference: [gjorgjevikj.github.io/yaPushButton](https://gjorgjevikj.github.io/yaPushButton/) and the comments in [`src/yaPushButton.h`](src/yaPushButton.h).

## Autorepeat timing

With the default values, a button pressed at time 0 calls the callback at:

| Class | Calls (ms after the press) |
|---|---|
| `PushButtonAutoRepeat` | 50 (the press, after debouncing), 500, 700, 900, 1100, ... |
| `PushButton2SpeedAutoRepeat` | 50, 500, 700, ..., 1900, then every 50 ms after 2000 |
| `PushButtonAutoAcceleratedRepeat` | 50, 500, 700, ..., 1900, then the period shrinks by 10 ms per repeat (190, 180, ...) down to 20 ms |

If `RepeatDelayAcc` is not greater than `RepeatDelay`, the faster speed (or the acceleration) starts with the first repeat. Autorepeat pauses while a possible release is being debounced, so no extra call comes after the button is released. If `loop()` was blocked for longer than a period, the timing restarts from now instead of making up for the missed calls.

## Examples

In the IDE: **File → Examples → yaPushButton**. The examples use buttons on pins 10, 11 and 12 (to GND), an LED on pin 13, a passive buzzer on pin 8 and a "device" (LED or relay) on pin 9, and print to the Serial Monitor (9600 baud).

| Example | Level | What it shows |
|---|---|---|
| [SimplePushButtonDemo](examples/SimplePushButtonDemo/SimplePushButtonDemo.ino) | ⭐ start here | Three `PushButton`s: press/release events, a 500 ms debounce used as a "long press", changing the debounce delay at run time |
| [AutoRepeatButtonDemo](examples/AutoRepeatButtonDemo/AutoRepeatButtonDemo.ino) | ⭐⭐ | One button of each autorepeat class, with callbacks |
| [CountDownTimer](examples/CountDownTimer/CountDownTimer.ino) | ⭐⭐⭐ | A complete minute countdown timer: set the time with accelerating + / - buttons, start/stop button, switching a device on and off |

## Tests

The library logic is tested on a PC, without a board: [extras/test](extras/test/test_yaPushButton.cpp) simulates `millis()` and the pin level (bouncing, glitches, `millis()` overflow, autorepeat timing, ...). With g++ installed, from the library folder:

```
g++ -std=c++11 -Wall -Wextra -I extras/test/mock -I src extras/test/test_yaPushButton.cpp -o test && ./test
```

GitHub Actions run these tests, compile all examples for Arduino Uno, ESP8266, ESP32, STM32 (Blue Pill) and Raspberry Pi Pico, and check the library with Arduino Lint on every push.

## Limitations

- Polling only: the functions must be called often (every pass through `loop()`); a `loop()` that is blocked (e.g. by `delay()`) delays the events. Not interrupt safe - do not call the functions from an interrupt handler.
- A press or release is reported `DebounceDelay` ms after it happens, and presses shorter than that are ignored.
- The callback has no parameters; use a global variable (or a separate function per button) to know which value to change.
- A press and release that both happen between two calls of `stateChanged()` are not reported.

## Changes in 1.0.0

- Fixed: builds on Linux/macOS (`Arduino.h` include), crash when `handle()` is called without a callback, `stateChanged()` and `handle()`/`heldDown()` stealing state changes from each other, duplicate keypress on a short glitch while held, `PushButtonAutoAcceleratedRepeat` ignoring `RepeatDelayAcc`.
- `RepeatMinPeriod` is now the actual minimum repeat period; autorepeat periods are exact (no drift).
- New: `isDown()` (debounced state), `YAPUSHBUTTON_VERSION` macros, internal pull-down for active high buttons where available; `stateChanged()` returns `ButtonStateChange` (add `default: break;` to a `switch` on it to avoid a compiler warning).
- Removed: `getSinglePress()`/`setSinglePress()` (internal), `assert()` checks.

Comments and issues are welcome.

## License

MIT. See [LICENSE](LICENSE).
