# matrix_display_stuff

ESP32-S3 sketches for a 64 × 32 HUB75 RGB LED panel.

## Which sketch to open

- **`internet_clock/internet_clock.ino`** is the complete project with phone controls: clock, weather, Brunnenhof transport times, full-screen text, Matrix Rain, Poop, Hacked, baseball scoreboard, and Halloween Arrow.
- **`matrix_go/matrix_go.ino`** is the annotated learning sketch. It currently shows solid red; choose another display function in `loop()` to experiment. Its clock starts from a manually entered time.
- The root-level `wifi.ino`, `get_time.ino`, and `web_server_display_mode.ino` are older integration examples. They are not standalone programs and each contains its own example `setup()`. Do not combine them as Arduino tabs or upload them over the complete project.

The old file named `matrix go.ino` was moved unchanged into the correctly named `matrix_go` sketch folder.

## Open, build, and upload

1. Open `internet_clock/internet_clock.ino` in Arduino IDE.
2. Install **esp32 by Espressif Systems**, **ESP32 HUB75 LED MATRIX PANEL DMA Display**, and **Adafruit GFX Library**. The learning sketch additionally needs **FastLED**.
3. Select the board settings for your ESP32-S3 and its USB port. The project was compiled with the generic **ESP32S3 Dev Module** target and ESP32 core **3.3.11**, HUB75 library **3.0.14**, and Adafruit GFX **1.12.6**.
4. Your existing local `internet_clock/wifi_secrets.h` contains the Wi-Fi settings. For a fresh checkout, copy `wifi_secrets.example.h` to `wifi_secrets.h`, then edit the copy. The local file is excluded from Git; keep it private.
5. Click **Verify**, then **Upload** when ready to replace the program running on the board.
6. Open Serial Monitor at **115200 baud**. Once Wi-Fi connects, it prints the control-page address. Open that address on a phone on the same network.

## Halloween Arrow

Choose **Halloween Arrow** from the control page. Enter up to 120 characters, choose **Left** or **Right** for the arrow, and set the scroll delay (smaller is faster). The orange arrow remains above the orange message. Text always scrolls right to left for easy reading, independently of the arrow direction. A small orange pumpkin and skull take turns appearing beside the arrow for two seconds, six seconds apart. An empty message leaves the arrow and occasional symbols.

Use the effect checkboxes to select static, black/grey/white static boxes, scanlines/vertical interference, chunky bands, arrow jumps, text glitches, the full-screen BOO glitch, dancing skeletons, the restoring screen, pumpkin/skull symbols, and extra glitch colours independently. Uncheck all effects for a plain orange arrow and message. Enable **Scroll the arrow in its pointing direction** to move the arrow left or right across the top, wrapping around at the edges. The message still travels right to left. Press **Show Halloween Arrow** to apply the choices; they stay selected until changed or the board restarts.

Settings are held in memory and reset when the board restarts. The panel's built-in font is best suited to plain text.

Halloween mode has full-screen colored static, rolling scanlines, vertical interference, chunky signal tears, brief arrow jumps, and colored ghosting across the text. Glitches build through ten stages lasting 7, 6.5, 6, 5.5, 5, 4.5, 3.5, 3, 2 and 1.5 seconds. Each stage gradually raises noise density, time spent glitching, arrow displacement and text corruption. Every glitch type has its own randomly chosen delay and duration: effects can overlap by chance, but do not share a beat or start together at stage boundaries. Only the last short stages become unreadable; the saved message survives. The separate black/grey/white static-box effect adds small patches of television noise; those patches never fill the whole panel. Effect checkboxes still control which kinds appear. Orange remains the main colour and the message always travels right to left. Every 62 seconds, the selected scenes run in this order: full-screen glitch with a clearly readable BOO held for 1.5 seconds, six seconds of dancing skeletons with separate random corner glitches and occasional light screen interference, two seconds of full-screen black/grey/white TV static, then a calm five-second restoring screen. Dance interference follows the existing static/line/band checkboxes and is drawn behind the skeletons to keep them visible. The TV static has its own checkbox. The restoring screen uses small cyan startup-style lettering and a smooth progress bar through Restoring, Loading, Checking, Syncing, Starting, and Connected/Ready. It has its own **Restoring screen** checkbox and contains no static, jitter or scanlines. It is a visual effect and does not change the actual Wi-Fi connection. The message pauses during this surprise and resumes from the same position. All effects run without blocking the phone controls.

The **Clocks** controls have independent switches for the top-right `HH:MM:SS` clock during the main display and the restoring-screen `HH:MM:SS.mmm` clock. The restoring clock uses a slim 3×5 font to fit milliseconds. The main clock is protected from glitches in the early stages, then becomes vulnerable in the final four stages. It is hidden during BOO, the skeleton dance and full-screen TV static. Clocks use the synchronized local time; dashes appear until the first time sync.

## Connection and display behaviour

- Wi-Fi and time synchronization happen in the background. Before the first successful time sync, the clock shows a connection message; the other display modes remain usable through the control page once Wi-Fi connects.
- Weather and transport requests run in a separate task and pass completed results to the display through queues. Slow services do not hold up animations or phone controls.
- Weather refreshes every 30 minutes, transport every minute, while those features are selected. Opening a feature fetches immediately if it has no cached result. Recent requests are reused; failed requests retry after 30 seconds.
- Missing or invalid responses display an unavailable/offline message rather than invented temperatures or times. Wi-Fi automatically reconnects when possible.
- Weather is configured for Zürich; transport uses Zürich, Brunnenhof. Change the constants near the top of the sketch to change these.
- Auto clock colour fades between cyan during the day and dim red at night. Manual colour and brightness remain available.

## Checks

Both complete sketches compile for `esp32:esp32:esp32s3`. The main sketch uses cJSON supplied with the ESP32 core, so it needs no extra JSON library.

`tests/network_data_test.cpp` checks real parser code against reordered/pretty-printed JSON, missing fields, negative temperatures, Unicode station names, delayed trips around midnight, and real-time predictions. To run these optional computer-side checks with a matching cJSON development library installed:

```sh
c++ -std=c++11 -Wall -Wextra -Werror $(pkg-config --cflags libcjson) tests/network_data_test.cpp $(pkg-config --libs libcjson) -o /tmp/matrix-network-data-test
/tmp/matrix-network-data-test
```

Compilation and computer-side checks cannot verify panel wiring, brightness, USB upload settings, or behaviour on the physical board.

Run `python3 tests/halloween_animation_test.py` to check the actual Halloween rendering functions against a simulated panel and clock. This covers independent random timing, varying burst intervals, clock wrap, increasing late-stage intensity, arrow direction, leftward scrolling, message pause/resume, skeleton corner noise, and drawing bounds for several complete 62-second cycles.
