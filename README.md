# ESP32 impact recorder

Capture the two seconds **before** a tap and two seconds after it. A classic ESP32 DevKit samples an MPU6050 at 100 Hz and streams one 401-row CSV event over USB serial. Sample 201 is the trigger at time zero. No network or SD card required.

## Wiring

| MPU6050 breakout | ESP32 DevKit |
| --- | --- |
| 3.3 V, GND | 3V3, GND |
| SDA, SCL | GPIO21, GPIO22 |
| INT | GPIO27 |
| AD0 | GND (address 0x68) |

Use a 3.3 V compatible breakout with pull-ups on SDA/SCL to 3.3 V. Connect USB with a data cable.

## Build and capture

Use an ESP-IDF **5.4.2** terminal in this checkout. Replace PORT with the serial port (e.g. COM5).

```sh
idf.py build
idf.py -p PORT flash monitor
```

Rest the sensor for at least two seconds, then tap its mount. After two more seconds, copy the lines between `BEGIN_CAPTURE` and `END_CAPTURE` into `event.csv`. Plot x_mg, y_mg and z_mg against t_us in a spreadsheet. The timestamps are relative to the triggering sample in microseconds. A resting axis aligned with gravity reads about ±1000 mg. A CI artifact contains the merged flash image and application binary.

## Acquisition

A data-ready interrupt wakes the sampler. Each I²C burst reads all three axes. The accelerometer range is ±8 g and the trigger is a total acceleration magnitude of at least 2 g, including gravity. The ring holds 200 historical samples, the triggering sample and 200 following samples. The device pauses capture while printing, then warms up again. It discards incomplete windows after missed interrupts, I²C errors or sample gaps over 15 ms. Events are volatile until exported.

## Host verification

```sh
gcc -std=c11 -Wall -Wextra -Werror -Imain tests/test_core.c main/capture.c -o test_capture
./test_capture
```

The host suite checks the 2 g boundary, signed full-scale readings, every ring position and all 401 timestamps and axis values against an independent trace. It interrupts acquisition just before completion using a timeout, a missing I²C reading, coalesced interrupts or a gap above 15 ms, then checks that the next event contains only fresh samples. CI also runs the suite with address and undefined-behavior sanitizers. For a bench check, record one stationary period and one tap. Verify 401 ordered timestamps, one zero and approximately two seconds on either side.

[MPU6050 register map](https://invensense.tdk.com/wp-content/uploads/2015/02/MPU-6000-Register-Map1.pdf) · [ESP-IDF I²C driver](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32/api-reference/peripherals/i2c.html)
