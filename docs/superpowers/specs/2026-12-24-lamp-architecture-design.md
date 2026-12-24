# Lamp architecture, first version

Items marked **(call)** are choices the owner has not explicitly made. Everything else was agreed in conversation.

## Intent

A lamp made from a 64x64 LED panel that shows different modes. The owner will keep adding and deleting modes, so the
main goal is a structure where a new mode is cheap to add and nothing else has to change. The gradient is a placeholder
that will be deleted later.

## Goals

1. One folder per mode. Adding a mode means one new folder plus one line in the mode list.
2. Every mode has its own adjustable colours and settings, and the web page shows them without mode-specific code.
3. The lamp creates its own Wi-Fi hotspot, and a phone or computer connected to it can control the lamp in a browser.
4. Choices survive a power cut.

## Not in this version

- Joining the owner's own Wi-Fi, Home Assistant, updating over Wi-Fi, a captive portal, tap or tilt control.
  The first two are the next steps and must fit without reworking the core.
- More than one mode, or a finished visual style for the web page.

## What would make this a failure

- Adding a mode requires edits to the web page, the API or the storage code.
- The web page, the buttons and later Home Assistant disagree about the lamp's state.
- The hotspot password ends up in the repository.
- A Wi-Fi problem stops the light from working.

## Current state

The hardware works: Adafruit MatrixPortal S3 (8 MB flash, 2 MB PSRAM), a 64x64 HUB75 panel, ESP-IDF 6.0.1, and
`esphome/esp-hub75` 0.4.2 with its default shift driver. `main/main.cpp` holds a test pattern and `main/board.h` the pins.
The panel has its own 5V supply whose current rating is still unknown.

## Approaches

| Approach | Trade-off |
|---|---|
| **One ESP-IDF component per area (picked by the owner)** | Clear boundaries and testable on a Mac, at the cost of a small build file per component |
| Everything inside `main/` | Simplest build, but parts get tangled as it grows |
| Every mode a self-registering component | No shared mode list, but extra linker setup for little gain |

## Structure

```text
main/                     creates the objects and starts them, nothing else
components/
  board/                  pin map, buttons
  display/                Canvas (plain pixels), Panel (HUB75 driver)
  modes/
    core/                 Mode, settings, colour type
    gradient/             GradientMode
    registry.cpp          the list of modes
  lamp/                   state, commands, render loop
  storage/                key-value store
  network/
    hotspot/              access point
  api/                    web server, JSON
web/                      index.html, style.css, app.js
test/host/                tests that run on the Mac
docs/
```

ESP-IDF only searches one level below `components/`, so each folder directly under it is one component and the folders
inside (`modes/gradient`, `network/hotspot`) are source folders of that component. `network/station` and
`integrations/home_assistant` are created when they are built.

Dependencies point one way: `api` -> `lamp` -> `modes` -> `display` (Canvas only). `lamp` also uses `storage` and
`display`. `board` and `display` do not know each other or the lamp: `main` passes the pins to `Panel` and connects the
buttons to `Lamp`. `modes` knows nothing about Wi-Fi, HTTP, storage or the HUB75 driver.
`network` knows nothing about the lamp.

## Modes

```cpp
class Mode {
public:
    virtual ~Mode() = default;
    virtual const char *id() const = 0;       // "gradient": stable, lowercase, at most 13 characters
    virtual const char *name() const = 0;     // "Gradient": shown to people
    virtual std::span<Setting *const> settings() = 0;
    virtual void start() {}                   // becomes active; allocate large buffers here
    virtual void stop() {}                    // no longer active; free them here
    virtual void render(Canvas &canvas, const Frame &frame) = 0;  // Frame: seconds since start, seconds since last frame
};
```

- `Setting` is a base class with a key and a label. This version has `ColorSetting` (RGB) and `NumberSetting`
  (whole number with min and max). Each has a default. More types can be added without touching existing modes.
- A setting validates its own new value and reports whether it was accepted.
- `registry.cpp` returns all modes in display order. The first one is the default.
- Modes draw at full brightness. Brightness belongs to the lamp.
- `GradientMode` blends smoothly back and forth between `first` (default red) and `second` (default blue), moving
  diagonally. `speed` runs from 1 to 100, default 40. **(call: two colours instead of today's full rainbow, as proposed)**

## Lamp

`Lamp` is the only owner of the state: on/off, brightness, active mode and every mode's settings. Everything that
changes the lamp calls the same methods, which validate the change and return success or an error.

- A mutex protects the state, because the web server and the render loop run in different tasks. The render loop aims
  for 30 frames per second or more and runs on the other core from Wi-Fi.
- Brightness is 1 to 100 percent for people. 100 percent maps to driver value 96 of 255, the current safe limit until
  the supply's rating is known. That limit is one named constant. Default 33 percent. The driver has a minimum on-time,
  so the lowest few percent may look the same. **(call)**
- Off means a black panel; Wi-Fi and the page keep working.
- Up and down buttons change brightness by 8 percentage points. Down stops at 1 percent. Pressing up while off
  only turns the lamp on, at its saved brightness. **(call)**
- Changes made while the lamp is off are accepted and saved, but do not turn it on. **(call)**
- Changing mode calls `stop()` on the old mode and `start()` on the new one, with no transition effect. **(call)**

## Storage

- A small `KeyValueStore` interface with an NVS version for the lamp and an in-memory version for tests.
- Stored: on/off, brightness, active mode, and one entry per mode with its settings as JSON.
- Written 2 seconds after the last change, so dragging a slider does not wear out the flash.
- An unknown saved mode falls back to the first mode. Unknown or invalid saved settings fall back to their defaults.
  Deleting a mode therefore never breaks startup.
- After a power cut the lamp returns exactly as it was, including off. **(call)**

## Hotspot

- Name `Lamp`, WPA2 or better, address `192.168.4.1`, up to 4 devices.
- A random 12-character password is made on first start, stored on the lamp, and printed in the USB log at every start.
  It leaves out characters that are easily confused. The page has no separate login: knowing the password gives control.
- If Wi-Fi fails to start, log the error and keep the lamp running.

## API and web page

| Request | Purpose |
|---|---|
| `GET /` and its CSS and JS | The page, built into the firmware |
| `GET /api/state` | Everything: on, brightness, active mode, and all modes with their settings, types, limits and values |
| `PATCH /api/state` | Change any of `on`, `brightness`, `mode` |
| `PATCH /api/modes/{id}/settings` | Change one or more settings of a mode |

- Colours travel as `"#rrggbb"`. A `PATCH` answers with the full new state.
- A `PATCH` with any invalid value changes nothing and answers 400 with `{"error": "..."}`. An unknown mode answers 404.
- The page is plain HTML, CSS and JavaScript with no build step and nothing loaded from the internet, because a phone on
  the hotspot has none. It works on a phone first.
- It shows on/off, brightness, the mode choice and the active mode's settings, built from `/api/state`. It refreshes every
  2 seconds so button presses show up, without overwriting a control being dragged, and says so when the lamp is unreachable.

## Flash layout

Two 3 MB app slots, so updating over Wi-Fi can be added later without changing the layout, plus space for saved settings.

## Checks

On the Mac, without the board: setting validation, lamp state changes, saving and restoring (including unknown modes and
bad data), JSON in and out, and the gradient producing its two colours.

On the lamp:

1. It starts with the gradient, and the hotspot appears with a password.
2. A phone can change on/off, brightness, both colours and speed, and the panel follows at once.
3. A button press shows up on the page within about 2 seconds.
4. Everything is as it was after unplugging and replugging.
5. No visible flicker while the page is in use, and at least 50 KB of internal memory stays free with a phone connected.

## Left to the builder

File names inside each component, the JSON library (`espressif/cjson` is no longer part of ESP-IDF 6 and comes from the
component registry), the Mac test runner, task sizes, use of PSRAM, exact page layout and exact gradient maths.
