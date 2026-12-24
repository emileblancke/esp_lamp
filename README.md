# esp_lamp

A lamp built from a 64x64 HUB75 LED panel and an Adafruit MatrixPortal S3, written with ESP-IDF 6.0.

The firmware currently shows a test pattern on repeat: red, green, blue, a row sweep and a moving gradient.
The up and down buttons change the brightness.

## Wiring

- The panel gets 5V DC (4A or more) from an external supply, through its own power connector.
- The MatrixPortal plugs into the panel's input connector and is powered over USB-C.
- Nothing is attached to the MatrixPortal's screw terminals.
- The address E solder jumper must match the panel (pin 8 or pin 16).

## Build and flash

    . ~/.espressif/tools/activate_idf_v6.0.1.sh
    idf.py build flash monitor
