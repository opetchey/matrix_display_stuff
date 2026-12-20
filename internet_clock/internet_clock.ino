/*
  ESP32-S3 + 64 x 32 HUB75 RGB LED matrix Internet clock

  Shows a 24-hour HH:MM clock.
  The colon flashes on and off every second.
  There is no seconds bar at the bottom of the panel.
*/

#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WebServer.h>
#include <time.h>
#include <sys/time.h>
#include "wifi_secrets.h"
#include "network_data.h"
#include "halloween_timing.h"
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>

#define PANEL_WIDTH 64
#define PANEL_HEIGHT 32
#define PANEL_CHAIN 1

#define R1_PIN 4
#define G1_PIN 5
#define B1_PIN 6

#define R2_PIN 7
#define G2_PIN 15
#define B2_PIN 16

#define A_PIN 17
#define B_PIN 18
#define C_PIN 8
#define D_PIN 3
#define E_PIN -1

#define LAT_PIN 10
#define OE_PIN 11
#define CLK_PIN 9

const int DISPLAY_BRIGHTNESS = 80;

const int DAY_RED = 0;
const int DAY_GREEN = 180;
const int DAY_BLUE = 255;

const int NIGHT_RED = 80;
const int NIGHT_GREEN = 0;
const int NIGHT_BLUE = 0;

const float WEATHER_LATITUDE = 47.3769;
const float WEATHER_LONGITUDE = 8.5417;
const unsigned long WEATHER_REFRESH_INTERVAL = 30UL * 60UL * 1000UL;

const char *TRAM_STATION_URL = "Z%C3%BCrich%2C%20Brunnenhof";
const unsigned long TRAM_REFRESH_INTERVAL = 60UL * 1000UL;
const unsigned long ARRIVAL_REFRESH_INTERVAL = 60UL * 1000UL;
const unsigned long HOMERUN_ANIMATION_LENGTH = 10UL * 1000UL;


const char *TIMEZONE = "CET-1CEST,M3.5.0,M10.5.0/3";

MatrixPanel_I2S_DMA *display = nullptr;
WebServer server(80);

enum ColourMode
{
    MODE_AUTO,
    MODE_MANUAL
};

enum MessageMode
{
    MESSAGE_NONE,
    MESSAGE_CUSTOM,
    MESSAGE_WEATHER,
    MESSAGE_TRAMS
};

enum DisplayMode
{
    DISPLAY_CLOCK,
    DISPLAY_ARRIVALS,
    DISPLAY_FULL_SCROLL,
    DISPLAY_MATRIX_RAIN,
    DISPLAY_POOP,
    DISPLAY_HACKED,
    DISPLAY_BASEBALL,
    DISPLAY_HALLOWEEN
};

ColourMode colourMode = MODE_AUTO;
MessageMode messageMode = MESSAGE_NONE;
DisplayMode displayMode = DISPLAY_CLOCK;

int manualRed = DAY_RED;
int manualGreen = DAY_GREEN;
int manualBlue = DAY_BLUE;
int manualBrightness = DISPLAY_BRIGHTNESS;
int scrollSpeed = 75;
int currentWeatherCode = -1;

bool forceClockRedraw = true;
bool showClockWeatherIcon = false;

String customScrollingText = "";
String fullScreenScrollingText = "";
String halloweenText = "TRICK OR TREAT!";
bool halloweenPointsRight = true;
bool halloweenArrowScrolls = false;
int halloweenArrowOffset = 0;
struct HalloweenEffects
{
    bool staticNoise = true;
    bool staticBoxes = true;
    bool scanlines = true;
    bool tears = true;
    bool arrowJumps = true;
    bool textGlitches = true;
    bool screenGlitch = true;
    bool skeletons = true;
    bool tvStatic = true;
    bool restoring = true;
    bool decorations = true;
    bool colours = true;
    bool mainClock = true;
    bool restoreClock = true;
};
HalloweenEffects halloweenEffects;
HalloweenBurst halloweenBursts[HALLOWEEN_BURST_COUNT];
bool halloweenNeedsRedraw = true;
int halloweenTextX = PANEL_WIDTH;
int halloweenScrollSpeed = 75;
unsigned long lastHalloweenStep = 0;
unsigned long halloweenAnimationStart = 0;
unsigned long lastHalloweenFrame = 0;
String weatherScrollingText = "";
String tramScrollingText = "";
String arrivalRows[4] = {
    "Loading",
    "",
    "",
    ""};
String arrivalTypes[4] = {"", "", "", ""};
String arrivalNumbers[4] = {"", "", "", ""};
String arrivalDestinations[4] = {"", "", "", ""};
String arrivalTimes[4] = {"", "", "", ""};
bool arrivalLate[4] = {false, false, false, false};
String baseballAwayCode = "AWY";
String baseballHomeCode = "HOM";
int baseballAwayRuns = 0;
int baseballHomeRuns = 0;
int baseballInning = 1;
int baseballBalls = 0;
int baseballStrikes = 0;
bool baseballTopInning = true;
bool baseballRunnerFirst = false;
bool baseballRunnerSecond = false;
bool baseballRunnerThird = false;
bool homerunAnimationActive = false;
int scrollingTextX = PANEL_WIDTH;
int fullScreenTextX = PANEL_WIDTH;
unsigned long lastScrollStep = 0;
unsigned long lastFullScreenScrollStep = 0;
unsigned long lastHackedFrame = 0;
unsigned long lastPoopFrame = 0;
unsigned long homerunAnimationStart = 0;

int matrixRainY[PANEL_WIDTH / 4];

void updateWeatherText();
void updateTramText();
void updateArrivalText();
void resetMatrixRain();
void drawVehicleIcon(int x, int y, String vehicleType);
void drawSpiderIcon(int x, int y);
void drawCannonIcon(int x, int y);

void connectToWiFi()
{
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_NAME, WIFI_PASSWORD);
    Serial.println("Connecting to Wi-Fi in the background");
}

void setupInternetTime()
{
    configTzTime(TIMEZONE, "pool.ntp.org", "time.google.com");
}

bool readLocalTime(struct tm *information)
{
    time_t current = time(nullptr);
    if (current < 1577836800) return false; // No synchronization yet.
    return localtime_r(&current, information) != nullptr;
}

void maintainWiFi()
{
    static unsigned long lastAttempt = 0;
    static bool wasConnected = false;
    static bool firstCheck = true;
    bool connected = WiFi.status() == WL_CONNECTED;
    if (connected && !wasConnected)
    {
        Serial.print("Control page: http://");
        Serial.println(WiFi.localIP());
        resetNetworkCache();
        forceClockRedraw = true;
    }
    if (!connected && (wasConnected || firstCheck))
    {
        currentWeatherCode = -1;
        weatherScrollingText = "Weather unavailable (offline)";
        tramScrollingText = "Tram departures unavailable (offline)";
        for (int row = 0; row < 4; ++row)
        {
            arrivalNumbers[row] = "";
            arrivalRows[row] = row == 0 ? "Offline" : "";
        }
        forceClockRedraw = true;
    }
    firstCheck = false;
    wasConnected = connected;
    if (!connected && millis() - lastAttempt >= 15000UL)
    {
        lastAttempt = millis();
        WiFi.reconnect();
    }
}

String htmlEscape(
    String text)
{
    text.replace("&", "&amp;");
    text.replace("<", "&lt;");
    text.replace(">", "&gt;");
    text.replace("\"", "&quot;");

    return text;
}

String getActiveScrollingText()
{
    if (messageMode == MESSAGE_NONE)
    {
        return "";
    }

    if (messageMode == MESSAGE_WEATHER)
    {
        return weatherScrollingText;
    }

    if (messageMode == MESSAGE_TRAMS)
    {
        return tramScrollingText;
    }

    return customScrollingText;
}





String weatherCodeToText(
    int weatherCode)
{
    if (weatherCode == 0)
    {
        return "Clear";
    }

    if (weatherCode == 1 || weatherCode == 2)
    {
        return "Partly cloudy";
    }

    if (weatherCode == 3) return "Overcast";

    if (weatherCode == 45 || weatherCode == 48)
    {
        return "Fog";
    }

    if ((weatherCode >= 51 && weatherCode <= 67) || (weatherCode >= 80 && weatherCode <= 82))
    {
        return "Rain";
    }

    if ((weatherCode >= 71 && weatherCode <= 77) || weatherCode == 85 || weatherCode == 86)
    {
        return "Snow";
    }

    if (weatherCode >= 95)
    {
        return "Thunderstorm";
    }

    return "Weather";
}



bool isBucheggplatzDirection(
    String destination)
{
    destination.toLowerCase();

    return destination.indexOf("bucheggplatz") >= 0 ||
           destination.indexOf("frankental") >= 0 ||
           destination.indexOf("seebach") >= 0 ||
           destination.indexOf("strassenverkehrsamt") >= 0;
}

// The network task owns all HTTP and JSON work. Drawing and web requests
// stay on the Arduino loop, receiving only completed records through queues.
QueueHandle_t networkRequests = nullptr;
QueueHandle_t networkResults = nullptr;
bool networkPending[NETWORK_JOB_COUNT] = {};
bool networkAttempted[NETWORK_JOB_COUNT] = {};
bool networkSucceeded[NETWORK_JOB_COUNT] = {};
unsigned long networkRequestedAt[NETWORK_JOB_COUNT] = {};
const unsigned long NETWORK_RETRY_INTERVAL = 30000UL;
const size_t MAX_RESPONSE_BYTES = 16384;

void resetNetworkCache()
{
    for (int job = 0; job < NETWORK_JOB_COUNT; ++job)
    {
        networkAttempted[job] = false;
    }
}

class LimitedResponseStream : public Stream
{
public:
    String body;
    bool overflow = false;
    LimitedResponseStream() { body.reserve(2048); }
    int available() override { return 0; }
    int read() override { return -1; }
    int peek() override { return -1; }
    void flush() override {}
    size_t write(uint8_t value) override { return write(&value, 1); }
    size_t write(const uint8_t *data, size_t length) override
    {
        if (body.length() + length > MAX_RESPONSE_BYTES)
        {
            overflow = true;
            return 0;
        }
        if (!body.concat((const char *)data, (unsigned int)length)) return 0;
        return length;
    }
};

String networkUrl(NetworkJob job)
{
    if (job == NETWORK_WEATHER)
    {
        return "http://api.open-meteo.com/v1/forecast?latitude=" +
               String(WEATHER_LATITUDE, 4) + "&longitude=" + String(WEATHER_LONGITUDE, 4) +
               "&current=weather_code&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_sum" +
               "&timezone=Europe%2FZurich&forecast_days=1";
    }
    String url = "http://transport.opendata.ch/v1/stationboard?station=" + String(TRAM_STATION_URL) +
                 "&limit=4&transportations%5B%5D=tram";
    if (job == NETWORK_ARRIVALS) url += "&type=arrival&transportations%5B%5D=bus";
    url += "&fields%5B%5D=stationboard/category&fields%5B%5D=stationboard/name";
    url += "&fields%5B%5D=stationboard/number&fields%5B%5D=stationboard/to";
    url += "&fields%5B%5D=stationboard/stop/arrival&fields%5B%5D=stationboard/stop/departure";
    url += "&fields%5B%5D=stationboard/stop/delay";
    url += "&fields%5B%5D=stationboard/stop/prognosis/arrival&fields%5B%5D=stationboard/stop/prognosis/departure";
    return url;
}

void networkWorker(void *)
{
    NetworkJob job;
    for (;;)
    {
        if (xQueueReceive(networkRequests, &job, portMAX_DELAY) != pdTRUE) continue;
        NetworkResult result = {};
        result.job = job;
        if (WiFi.status() == WL_CONNECTED)
        {
            HTTPClient http;
            http.setConnectTimeout(2500);
            http.setTimeout(3000);
            http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
            if (http.begin(networkUrl(job)) && http.GET() == HTTP_CODE_OK)
            {
                int expectedSize = http.getSize();
                if (expectedSize <= int(MAX_RESPONSE_BYTES))
                {
                    LimitedResponseStream response;
                    int received = http.writeToStream(&response);
                    if (received > 0 && !response.overflow)
                    {
                        result.success = job == NETWORK_WEATHER
                            ? parseWeather(response.body.c_str(), result)
                            : parseTransport(response.body.c_str(), result);
                    }
                }
            }
            http.end();
        }
        xQueueSend(networkResults, &result, portMAX_DELAY);
    }
}

void setupNetworkWorker()
{
    networkRequests = xQueueCreate(NETWORK_JOB_COUNT, sizeof(NetworkJob));
    networkResults = xQueueCreate(NETWORK_JOB_COUNT, sizeof(NetworkResult));
    if (!networkRequests || !networkResults ||
        xTaskCreate(networkWorker, "matrix-network", 8192, nullptr, 1, nullptr) != pdPASS)
    {
        if (networkRequests) vQueueDelete(networkRequests);
        if (networkResults) vQueueDelete(networkResults);
        networkRequests = nullptr;
        networkResults = nullptr;
        Serial.println("Network updates unavailable: insufficient memory");
    }
}

void requestNetworkUpdate(NetworkJob job, unsigned long interval)
{
    if (!networkRequests || networkPending[job] || WiFi.status() != WL_CONNECTED) return;
    // A new mode fetches immediately. Reopening a mode reuses recent data.
    unsigned long wait = networkSucceeded[job] ? interval : NETWORK_RETRY_INTERVAL;
    if (networkAttempted[job] && millis() - networkRequestedAt[job] < wait) return;
    if (xQueueSend(networkRequests, &job, 0) == pdTRUE)
    {
        networkPending[job] = true;
        networkAttempted[job] = true;
        networkRequestedAt[job] = millis();
    }
}

void applyNetworkResults()
{
    if (!networkResults) return;
    NetworkResult result;
    while (xQueueReceive(networkResults, &result, 0) == pdTRUE)
    {
        networkPending[result.job] = false;
        networkSucceeded[result.job] = result.success;
        if (result.job == NETWORK_WEATHER)
        {
            if (result.success)
            {
                currentWeatherCode = result.weatherCode;
                weatherScrollingText = "Today's weather: " + weatherCodeToText(result.dailyWeatherCode) +
                    ", high " + String(result.highTemperature) + "C, low " + String(result.lowTemperature) +
                    "C, rain " + String(result.rain, 1) + "mm";
            }
            else
            {
                currentWeatherCode = -1;
                weatherScrollingText = "Weather unavailable";
            }
        }
        else if (result.job == NETWORK_TRAMS)
        {
            tramScrollingText = result.success ? "No Brunnenhof tram departures found" : "Tram departures unavailable";
            if (result.success && result.count > 0)
            {
                tramScrollingText = "Brunnenhof trams:";
                for (int i = 0; i < result.count; ++i)
                {
                    if (i) tramScrollingText += " |";
                    tramScrollingText += " " + String(result.arrivals[i].number) + " " + String(result.arrivals[i].time);
                    if (result.arrivals[i].late) tramScrollingText += " (late)";
                    if (result.arrivals[i].destination[0]) tramScrollingText += " to " + String(result.arrivals[i].destination);
                }
            }
        }
        else
        {
            for (int i = 0; i < 4; ++i)
            {
                bool present = result.success && i < result.count;
                arrivalRows[i] = "";
                arrivalTypes[i] = present ? result.arrivals[i].category : "";
                arrivalNumbers[i] = present ? result.arrivals[i].number : "";
                arrivalDestinations[i] = present ? result.arrivals[i].destination : "";
                arrivalTimes[i] = present ? result.arrivals[i].time : "";
                arrivalLate[i] = present && result.arrivals[i].late;
            }
            if (!result.success || !result.count) arrivalRows[0] = result.success ? "No arrivals" : "Offline";
        }
        scrollingTextX = PANEL_WIDTH;
        forceClockRedraw = true;
    }
}

void updateWeatherText()
{
    if (weatherScrollingText.length() == 0) weatherScrollingText = "Loading weather...";
    requestNetworkUpdate(NETWORK_WEATHER, WEATHER_REFRESH_INTERVAL);
}

void updateTramText()
{
    if (tramScrollingText.length() == 0) tramScrollingText = "Loading tram departures...";
    requestNetworkUpdate(NETWORK_TRAMS, TRAM_REFRESH_INTERVAL);
}





void updateArrivalText()
{
    requestNetworkUpdate(NETWORK_ARRIVALS, ARRIVAL_REFRESH_INTERVAL);
}

String getDisplayModeText()
{
    if (displayMode == DISPLAY_HALLOWEEN)
    {
        return "Halloween";
    }

    if (displayMode == DISPLAY_ARRIVALS)
    {
        return "Arrivals";
    }

    if (displayMode == DISPLAY_FULL_SCROLL)
    {
        return "Full Text";
    }

    if (displayMode == DISPLAY_MATRIX_RAIN)
    {
        return "Matrix Rain";
    }

    if (displayMode == DISPLAY_POOP)
    {
        return "Poop";
    }

    if (displayMode == DISPLAY_HACKED)
    {
        return "Hacked";
    }

    if (displayMode == DISPLAY_BASEBALL)
    {
        return "Baseball Scoreboard";
    }

    return "Clock";
}

String getMessageModeText()
{
    if (messageMode == MESSAGE_CUSTOM)
    {
        return "Custom";
    }

    if (messageMode == MESSAGE_WEATHER)
    {
        return "Weather";
    }

    if (messageMode == MESSAGE_TRAMS)
    {
        return "Brunnenhof Trams";
    }

    return "No Text";
}

String getPageStart(
    String title)
{
    String page = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>TITLETEXT</title>
  <style>
    body {
      margin: 0;
      padding: 24px;
      background: #111;
      color: white;
      font-family: -apple-system, BlinkMacSystemFont, sans-serif;
    }

    main {
      max-width: 420px;
      margin: 0 auto;
    }

    h1 {
      margin: 0 0 8px;
      font-size: 28px;
    }

    p {
      margin: 0 0 24px;
      color: #aaa;
    }

    label {
      display: block;
      margin-top: 18px;
      font-weight: 700;
    }

    input[type="range"] {
      width: 100%;
      margin-top: 10px;
    }

    input[type="text"] {
      box-sizing: border-box;
      width: 100%;
      margin-top: 10px;
      padding: 14px;
      border: 1px solid #555;
      border-radius: 8px;
      background: #222;
      color: white;
      font-size: 18px;
    }

    input[type="number"] {
      box-sizing: border-box;
      width: 100%;
      margin-top: 10px;
      padding: 14px;
      border: 1px solid #555;
      border-radius: 8px;
      background: #222;
      color: white;
      font-size: 18px;
    }

    input[type="checkbox"] {
      transform: scale(1.2);
    }

    button {
      width: 100%;
      margin-top: 18px;
      padding: 16px;
      border: 0;
      border-radius: 12px;
      color: white;
      background: #246bfe;
      font-size: 18px;
      font-weight: 700;
    }

    .auto {
      background: #444;
    }

    .mode-button {
      background: #333;
    }

    .swatch {
      height: 44px;
      border-radius: 8px;
      margin-top: 18px;
      border: 1px solid #555;
      background: rgb(RVAL, GVAL, BVAL);
    }

    .palette {
      display: grid;
      grid-template-columns: repeat(4, 1fr);
      gap: 10px;
      margin-top: 24px;
    }

    .preset {
      width: 100%;
      height: 48px;
      margin: 0;
      padding: 0;
      border: 2px solid #555;
      border-radius: 8px;
      font-size: 0;
    }

    .tabs {
      display: grid;
      grid-template-columns: 1fr 1fr 1fr 1fr;
      gap: 10px;
      margin-top: 24px;
    }

    .display-tabs {
      grid-template-columns: 1fr 1fr 1fr;
    }

    .tab {
      margin: 0;
      padding: 12px;
      background: #333;
      font-size: 15px;
    }

    .active {
      background: #246bfe;
    }

    .nav {
      display: inline-block;
      color: #9fc4ff;
      margin-bottom: 18px;
      text-decoration: none;
      font-weight: 700;
    }

    .switch-row {
      display: flex;
      align-items: center;
      justify-content: space-between;
      gap: 16px;
      margin-top: 18px;
      font-weight: 700;
    }

    .switch {
      position: relative;
      width: 58px;
      height: 32px;
    }

    .switch input {
      opacity: 0;
      width: 0;
      height: 0;
    }

    .slider {
      position: absolute;
      cursor: pointer;
      inset: 0;
      background: #444;
      border-radius: 32px;
    }

    .slider:before {
      position: absolute;
      content: "";
      width: 24px;
      height: 24px;
      left: 4px;
      bottom: 4px;
      background: white;
      border-radius: 50%;
      transition: 0.15s;
    }

    .switch input:checked + .slider {
      background: #246bfe;
    }

    .switch input:checked + .slider:before {
      transform: translateX(26px);
    }

    .field-grid {
      display: grid;
      grid-template-columns: 1fr 1fr;
      gap: 12px;
    }

    .check-grid {
      display: grid;
      grid-template-columns: 1fr 1fr 1fr;
      gap: 12px;
      margin-top: 12px;
    }

    .check-grid label {
      margin: 0;
      padding: 14px;
      border-radius: 8px;
      background: #222;
      text-align: center;
    }

    .score-row {
      display: grid;
      grid-template-columns: 1fr 56px;
      gap: 8px;
      align-items: end;
    }

    .score-row button,
    .count-row button {
      margin-top: 10px;
      padding: 14px;
    }

    .count-row {
      display: grid;
      grid-template-columns: 1fr 56px 88px;
      gap: 8px;
      align-items: end;
    }

    .reset-button {
      background: #555;
      font-size: 16px;
    }
  </style>
</head>
<body>
  <main>
)rawliteral";

    page.replace("TITLETEXT", title);

    return page;
}

String getPageEnd()
{
    return R"rawliteral(
  </main>
</body>
</html>
)rawliteral";
}

String getMainPage()
{
    String page = getPageStart("Matrix Control");

    page += "<h1>Matrix Control</h1>";
    page += "<p>Current display: ";
    page += getDisplayModeText();
    page += "</p>";
    page += R"rawliteral(
    <form action="/display-clock" method="get"><button type="submit">Clock</button></form>
    <form action="/display-arrivals" method="get"><button type="submit">Arrivals</button></form>
    <form action="/display-full-scroll" method="get"><button type="submit">Full-Screen Text</button></form>
    <form action="/display-matrix-rain" method="get"><button type="submit">Matrix Rain</button></form>
    <form action="/display-poop" method="get"><button type="submit">Poop</button></form>
    <form action="/display-hacked" method="get"><button type="submit">Hacked</button></form>
    <form action="/display-baseball" method="get"><button type="submit">Baseball Scoreboard</button></form>
    <form action="/display-halloween" method="get"><button style="background: #ff8000; color: #111" type="submit">Halloween Arrow</button></form>
)rawliteral";

    page += getPageEnd();

    return page;
}

String getClockPage()
{
    String modeText = colourMode == MODE_AUTO ? "Auto" : "Manual";
    String messageModeText = getMessageModeText();
    String activeScrollingText = getActiveScrollingText();
    String currentMessage = activeScrollingText.length() > 0 ? htmlEscape(activeScrollingText) : "None";
    String weatherIconChecked = showClockWeatherIcon ? "checked" : "";

    String page = getPageStart("Clock Options");
    page.reserve(14000);

    page += R"rawliteral(
    <a class="nav" href="/">Back to modes</a>
    <h1>Clock</h1>
    <p>Colour mode: MODETEXT</p>
    <div class="swatch" id="swatch"></div>

    <div class="switch-row">
      <span>Clock weather icon</span>
      <label class="switch">
        <input id="clockWeatherIcon" type="checkbox" ICONCHECKED>
        <span class="slider"></span>
      </label>
    </div>

    <form action="/manual" method="get">
      <label>Red <span id="redValue">RVAL</span></label>
      <input id="red" name="r" type="range" min="0" max="255" value="RVAL">

      <label>Green <span id="greenValue">GVAL</span></label>
      <input id="green" name="g" type="range" min="0" max="255" value="GVAL">

      <label>Blue <span id="blueValue">BVAL</span></label>
      <input id="blue" name="b" type="range" min="0" max="255" value="BVAL">

      <label>Brightness <span id="brightnessValue">BRIVAL</span></label>
      <input id="brightness" name="brightness" type="range" min="1" max="255" value="BRIVAL">

      <button class="mode-button MANUALMODETAB" type="submit">Use Manual Colour</button>
    </form>

    <form action="/auto" method="get">
      <button class="mode-button AUTOMODETAB" type="submit">Use Auto Day/Night Mode</button>
    </form>

    <form action="/message" method="get">
      <label>Scrolling text</label>
      <input name="text" type="text" maxlength="120" placeholder="Type a message">
      <label>Scroll speed <span id="scrollSpeedValue">SCROLLSPEED</span></label>
      <input id="scrollSpeed" name="speed" type="range" min="20" max="250" value="SCROLLSPEED">
      <p>Message source: MSGMODE</p>
      <p>Current message: MSGTEXT</p>
      <button type="submit">Show Scrolling Text</button>
    </form>

    <form action="/message-none" method="get">
      <button class="mode-button" type="submit">No Scrolling Text</button>
    </form>

    <div class="tabs">
      <form action="/message-custom" method="get"><button class="tab CUSTOMTAB" type="submit">Custom</button></form>
      <form action="/message-weather" method="get"><button class="tab WEATHERTAB" type="submit">Weather</button></form>
      <form action="/message-trams" method="get"><button class="tab TRAMTAB" type="submit">Trams</button></form>
      <form action="/message-none" method="get"><button class="tab NONETAB" type="submit">None</button></form>
    </div>

    <div class="palette">
      <button class="preset" type="button" style="background: rgb(0, 180, 255)" data-r="0" data-g="180" data-b="255">Cyan</button>
      <button class="preset" type="button" style="background: rgb(80, 0, 0)" data-r="80" data-g="0" data-b="0">Dim red</button>
      <button class="preset" type="button" style="background: rgb(255, 0, 0)" data-r="255" data-g="0" data-b="0">Red</button>
      <button class="preset" type="button" style="background: rgb(0, 255, 0)" data-r="0" data-g="255" data-b="0">Green</button>
      <button class="preset" type="button" style="background: rgb(0, 0, 255)" data-r="0" data-g="0" data-b="255">Blue</button>
      <button class="preset" type="button" style="background: rgb(255, 255, 0)" data-r="255" data-g="255" data-b="0">Yellow</button>
      <button class="preset" type="button" style="background: rgb(255, 0, 255)" data-r="255" data-g="0" data-b="255">Magenta</button>
      <button class="preset" type="button" style="background: rgb(255, 255, 255)" data-r="255" data-g="255" data-b="255">White</button>
    </div>

  <script>
    const red = document.getElementById('red');
    const green = document.getElementById('green');
    const blue = document.getElementById('blue');
    const brightness = document.getElementById('brightness');
    const scrollSpeed = document.getElementById('scrollSpeed');
    const clockWeatherIcon = document.getElementById('clockWeatherIcon');
    const swatch = document.getElementById('swatch');

    function updateLabels() {
      document.getElementById('redValue').textContent = red.value;
      document.getElementById('greenValue').textContent = green.value;
      document.getElementById('blueValue').textContent = blue.value;
      document.getElementById('brightnessValue').textContent = brightness.value;
      document.getElementById('scrollSpeedValue').textContent = scrollSpeed.value;
      swatch.style.background = `rgb(${red.value}, ${green.value}, ${blue.value})`;
    }

    let manualTimer;
    function sendManual() {
      updateLabels();
      clearTimeout(manualTimer);
      manualTimer = setTimeout(() => {
        fetch(`/manual?r=${red.value}&g=${green.value}&b=${blue.value}&brightness=${brightness.value}&live=1`);
      }, 100);
    }

    red.addEventListener('input', sendManual);
    green.addEventListener('input', sendManual);
    blue.addEventListener('input', sendManual);
    brightness.addEventListener('input', sendManual);

    scrollSpeed.addEventListener('input', () => {
      updateLabels();
      fetch(`/scroll-speed?speed=${scrollSpeed.value}`);
    });

    clockWeatherIcon.addEventListener('change', () => {
      fetch(`/clock-weather-icon?enabled=${clockWeatherIcon.checked ? 1 : 0}`);
    });

    document.querySelectorAll('.preset').forEach((preset) => {
      preset.addEventListener('click', () => {
        red.value = preset.dataset.r;
        green.value = preset.dataset.g;
        blue.value = preset.dataset.b;
        sendManual();
      });
    });
  </script>
)rawliteral";

    page.replace("RVAL", String(manualRed));
    page.replace("GVAL", String(manualGreen));
    page.replace("BVAL", String(manualBlue));
    page.replace("BRIVAL", String(manualBrightness));
    page.replace("SCROLLSPEED", String(scrollSpeed));
    page.replace("ICONCHECKED", weatherIconChecked);
    page.replace("MSGMODE", messageModeText);
    page.replace("AUTOMODETAB", colourMode == MODE_AUTO ? "active" : "");
    page.replace("MANUALMODETAB", colourMode == MODE_MANUAL ? "active" : "");
    page.replace("NONETAB", messageMode == MESSAGE_NONE ? "active" : "");
    page.replace("CUSTOMTAB", messageMode == MESSAGE_CUSTOM ? "active" : "");
    page.replace("WEATHERTAB", messageMode == MESSAGE_WEATHER ? "active" : "");
    page.replace("TRAMTAB", messageMode == MESSAGE_TRAMS ? "active" : "");
    page.replace("MODETEXT", modeText);
    page.replace("MSGTEXT", currentMessage);

    page += getPageEnd();

    return page;
}

String getFullTextPage()
{
    String page = getPageStart("Full Text");

    page += R"rawliteral(
    <a class="nav" href="/">Back to modes</a>
    <h1>Full-Screen Text</h1>
    <form action="/full-scroll" method="get">
      <label>Text</label>
      <input name="text" type="text" maxlength="120" placeholder="Type a full-screen message">
      <label>Scroll speed <span id="scrollSpeedValue">SCROLLSPEED</span></label>
      <input id="scrollSpeed" name="speed" type="range" min="20" max="250" value="SCROLLSPEED">
      <button type="submit">Show Full-Screen Text</button>
    </form>
    <script>
      const scrollSpeed = document.getElementById('scrollSpeed');
      scrollSpeed.addEventListener('input', () => {
        document.getElementById('scrollSpeedValue').textContent = scrollSpeed.value;
        fetch(`/scroll-speed?speed=${scrollSpeed.value}`);
      });
    </script>
)rawliteral";

    page.replace("SCROLLSPEED", String(scrollSpeed));
    page += getPageEnd();

    return page;
}

String halloweenCheckbox(const char *name, const char *label, bool checked)
{
    return String("<label><input type=\"checkbox\" name=\"") + name + "\"" +
           (checked ? " checked" : "") + "> " + label + "</label>";
}

String getHalloweenPage()
{
    String page = getPageStart("Halloween Arrow");
    page += R"rawliteral(
    <a class="nav" href="/">Back to modes</a>
    <h1 style="color: #ff8000">Halloween Arrow</h1>
    <p>Orange text scrolls right to left with colorful glitches, jumping arrows, pumpkins, skulls and a dancing skeleton surprise.</p>
    <form action="/halloween" method="post">
      <label for="halloweenText">Your message</label>
      <input id="halloweenText" name="text" type="text" maxlength="120" value="HALLOWEENTEXT">
      <label>Arrow direction</label>
      <div class="field-grid">
        <label><input name="direction" type="radio" value="left" LEFTCHECKED> Left &larr;</label>
        <label><input name="direction" type="radio" value="right" RIGHTCHECKED> Right &rarr;</label>
      </div>
      ARROWSCROLLOPTION
      <p>Text always scrolls right to left. The arrow can move in either direction.</p>
      <h2>Choose your effects</h2>
      HALLOWEENOPTIONS
      <label for="halloweenSpeed">Scroll delay (smaller is faster)</label>
      <input id="halloweenSpeed" name="speed" type="range" min="20" max="250" value="HALLOWEENSPEED">
      <button style="background: #ff8000; color: #111" type="submit">Show Halloween Arrow</button>
    </form>
)rawliteral";
    page.replace("LEFTCHECKED", halloweenPointsRight ? "" : "checked");
    page.replace("RIGHTCHECKED", halloweenPointsRight ? "checked" : "");
    page.replace("HALLOWEENSPEED", String(halloweenScrollSpeed));
    page.replace("ARROWSCROLLOPTION", halloweenCheckbox("arrowScroll", "Scroll the arrow in its pointing direction", halloweenArrowScrolls));
    String options;
    options.reserve(1400);
    options += halloweenCheckbox("fxStatic", "Full-screen static", halloweenEffects.staticNoise);
    options += halloweenCheckbox("fxStaticBoxes", "Black, grey and white static boxes", halloweenEffects.staticBoxes);
    options += halloweenCheckbox("fxLines", "Scanlines and vertical interference", halloweenEffects.scanlines);
    options += halloweenCheckbox("fxTears", "Chunky glitch bands", halloweenEffects.tears);
    options += halloweenCheckbox("fxArrow", "Arrow jumps", halloweenEffects.arrowJumps);
    options += halloweenCheckbox("fxText", "Text glitches", halloweenEffects.textGlitches);
    options += halloweenCheckbox("fxScreen", "Full-screen BOO glitch", halloweenEffects.screenGlitch);
    options += halloweenCheckbox("fxSkeletons", "Dancing skeletons", halloweenEffects.skeletons);
    options += halloweenCheckbox("fxTVStatic", "Two-second black/white TV static", halloweenEffects.tvStatic);
    options += halloweenCheckbox("fxRestore", "Restoring screen", halloweenEffects.restoring);
    options += halloweenCheckbox("fxDecorations", "Pumpkin and skull symbols", halloweenEffects.decorations);
    options += halloweenCheckbox("fxColours", "Extra glitch colours", halloweenEffects.colours);
    options += "<h2>Clocks</h2>";
    options += halloweenCheckbox("showMainClock", "Top-right clock during the main display", halloweenEffects.mainClock);
    options += halloweenCheckbox("showRestoreClock", "Precise clock on the restoring screen", halloweenEffects.restoreClock);
    page.replace("HALLOWEENOPTIONS", options);
    // Insert user text last so template words in a message stay untouched.
    page.replace("HALLOWEENTEXT", htmlEscape(halloweenText));
    page += getPageEnd();
    return page;
}

void resetHalloweenScroll()
{
    resetHalloweenBursts();
    halloweenTextX = PANEL_WIDTH;
    halloweenArrowOffset = 0;
    lastHalloweenStep = millis();
    halloweenAnimationStart = millis();
    halloweenNeedsRedraw = true;
}

void handleDisplayHalloween()
{
    displayMode = DISPLAY_HALLOWEEN;
    display->setBrightness8(colourMode == MODE_MANUAL ? manualBrightness : DISPLAY_BRIGHTNESS);
    resetHalloweenScroll();
    server.send(200, "text/html", getHalloweenPage());
}

void handleHalloween()
{
    if (server.method() == HTTP_POST)
    {
        halloweenArrowScrolls = server.hasArg("arrowScroll");
        halloweenEffects.staticNoise = server.hasArg("fxStatic");
        halloweenEffects.staticBoxes = server.hasArg("fxStaticBoxes");
        halloweenEffects.scanlines = server.hasArg("fxLines");
        halloweenEffects.tears = server.hasArg("fxTears");
        halloweenEffects.arrowJumps = server.hasArg("fxArrow");
        halloweenEffects.textGlitches = server.hasArg("fxText");
        halloweenEffects.screenGlitch = server.hasArg("fxScreen");
        halloweenEffects.skeletons = server.hasArg("fxSkeletons");
        halloweenEffects.tvStatic = server.hasArg("fxTVStatic");
        halloweenEffects.restoring = server.hasArg("fxRestore");
        halloweenEffects.decorations = server.hasArg("fxDecorations");
        halloweenEffects.colours = server.hasArg("fxColours");
        halloweenEffects.mainClock = server.hasArg("showMainClock");
        halloweenEffects.restoreClock = server.hasArg("showRestoreClock");
        if (server.hasArg("text"))
        {
            halloweenText = server.arg("text");
            if (halloweenText.length() > 120)
            {
                halloweenText.remove(120);
            }
        }
        if (server.hasArg("direction"))
        {
            halloweenPointsRight = server.arg("direction") == "right";
        }
        if (server.hasArg("speed"))
        {
            halloweenScrollSpeed = constrain(server.arg("speed").toInt(), 20, 250);
        }
        displayMode = DISPLAY_HALLOWEEN;
        display->setBrightness8(colourMode == MODE_MANUAL ? manualBrightness : DISPLAY_BRIGHTNESS);
        resetHalloweenScroll();
        server.sendHeader("Location", "/halloween");
        server.send(303, "text/plain", "");
        return;
    }
    server.send(200, "text/html", getHalloweenPage());
}

String getSimpleModePage(
    String title,
    String body,
    String action)
{
    String page = getPageStart(title);

    page += "<a class=\"nav\" href=\"/\">Back to modes</a>";
    page += "<h1>";
    page += title;
    page += "</h1>";
    page += "<p>";
    page += body;
    page += "</p>";
    page += "<form action=\"";
    page += action;
    page += "\" method=\"get\"><button type=\"submit\">Show ";
    page += title;
    page += "</button></form>";
    page += getPageEnd();

    return page;
}

String getArrivalsPage()
{
    return getSimpleModePage(
        "Arrivals",
        "Shows the next Brunnenhof tram and bus arrivals.",
        "/display-arrivals");
}

String getMatrixRainPage()
{
    return getSimpleModePage(
        "Matrix Rain",
        "Falling green script display mode.",
        "/display-matrix-rain");
}

String getPoopPage()
{
    return getSimpleModePage(
        "Poop",
        "Animated pixel-art poop display mode.",
        "/display-poop");
}

String getHackedPage()
{
    return getSimpleModePage(
        "Hacked",
        "A harmless glitchy hacked-looking display mode.",
        "/display-hacked");
}

String getBaseballPage()
{
    String firstChecked = baseballRunnerFirst ? "checked" : "";
    String secondChecked = baseballRunnerSecond ? "checked" : "";
    String thirdChecked = baseballRunnerThird ? "checked" : "";
    String topChecked = baseballTopInning ? "checked" : "";
    String bottomChecked = baseballTopInning ? "" : "checked";
    String page = getPageStart("Baseball Scoreboard");

    page += R"rawliteral(
    <a class="nav" href="/">Back to modes</a>
    <h1>Baseball Scoreboard</h1>
    <form action="/baseball" method="post">
      <div class="field-grid">
        <div>
          <label>Away Code</label>
          <input name="away" type="text" maxlength="3" value="AWAYCODE">
        </div>
        <div>
          <label>Home Code</label>
          <input name="home" type="text" maxlength="3" value="HOMECODE">
        </div>
      </div>

      <div class="field-grid">
        <div>
          <label>Away Runs</label>
          <div class="score-row">
            <input name="awayRuns" type="number" min="0" max="99" value="AWAYRUNS">
            <button name="awayRunsDelta" value="1" type="submit">+</button>
          </div>
        </div>
        <div>
          <label>Home Runs</label>
          <div class="score-row">
            <input name="homeRuns" type="number" min="0" max="99" value="HOMERUNS">
            <button name="homeRunsDelta" value="1" type="submit">+</button>
          </div>
        </div>
      </div>

      <div class="field-grid">
        <div>
          <label>Inning</label>
          <input name="inning" type="number" min="1" max="99" value="INNING">
        </div>
      </div>

      <div class="field-grid">
        <div>
          <label>Balls</label>
          <div class="count-row">
            <input name="balls" type="number" min="0" max="3" value="BALLS">
            <button name="ballsDelta" value="1" type="submit">+</button>
            <button class="reset-button" name="ballsReset" value="1" type="submit">Reset</button>
          </div>
        </div>
        <div>
          <label>Strikes</label>
          <div class="count-row">
            <input name="strikes" type="number" min="0" max="2" value="STRIKES">
            <button name="strikesDelta" value="1" type="submit">+</button>
            <button class="reset-button" name="strikesReset" value="1" type="submit">Reset</button>
          </div>
        </div>
      </div>

      <label>Half inning</label>
      <div class="check-grid">
        <label><input name="half" type="radio" value="top" TOPCHECKED> Top</label>
        <label><input name="half" type="radio" value="bottom" BOTTOMCHECKED> Bottom</label>
      </div>
      <button name="nextHalf" value="1" type="submit">Next Half Inning</button>

      <label>Runners on base</label>
      <div class="check-grid">
        <label><input name="runner1" type="checkbox" RUNNER1> 1st</label>
        <label><input name="runner2" type="checkbox" RUNNER2> 2nd</label>
        <label><input name="runner3" type="checkbox" RUNNER3> 3rd</label>
      </div>

      <button name="homerun" value="1" type="submit">Home Run</button>
      <button type="submit">Update Scoreboard</button>
    </form>
)rawliteral";

    page.replace("AWAYCODE", htmlEscape(baseballAwayCode));
    page.replace("HOMECODE", htmlEscape(baseballHomeCode));
    page.replace("AWAYRUNS", String(baseballAwayRuns));
    page.replace("HOMERUNS", String(baseballHomeRuns));
    page.replace("INNING", String(baseballInning));
    page.replace("BALLS", String(baseballBalls));
    page.replace("STRIKES", String(baseballStrikes));
    page.replace("TOPCHECKED", topChecked);
    page.replace("BOTTOMCHECKED", bottomChecked);
    page.replace("RUNNER1", firstChecked);
    page.replace("RUNNER2", secondChecked);
    page.replace("RUNNER3", thirdChecked);
    page += getPageEnd();

    return page;
}

String getControlPage()
{
    return getMainPage();
}

void handleHomePage()
{
    server.send(
        200,
        "text/html",
        getControlPage());
}

void handleManualMode()
{
    if (server.hasArg("r"))
    {
        manualRed = constrain(server.arg("r").toInt(), 0, 255);
    }

    if (server.hasArg("g"))
    {
        manualGreen = constrain(server.arg("g").toInt(), 0, 255);
    }

    if (server.hasArg("b"))
    {
        manualBlue = constrain(server.arg("b").toInt(), 0, 255);
    }

    if (server.hasArg("brightness"))
    {
        manualBrightness = constrain(server.arg("brightness").toInt(), 1, 255);
    }

    colourMode = MODE_MANUAL;
    if (displayMode != DISPLAY_HACKED && displayMode != DISPLAY_MATRIX_RAIN && displayMode != DISPLAY_POOP)
    {
        display->setBrightness8(manualBrightness);
    }
    forceClockRedraw = true;

    if (server.hasArg("live"))
    {
        server.send(200, "text/plain", "OK");
        return;
    }

    server.send(
        200,
        "text/html",
        getClockPage());
}

void handleAutoMode()
{
    colourMode = MODE_AUTO;
    if (displayMode != DISPLAY_HACKED && displayMode != DISPLAY_MATRIX_RAIN && displayMode != DISPLAY_POOP)
    {
        display->setBrightness8(DISPLAY_BRIGHTNESS);
    }
    forceClockRedraw = true;

    server.send(
        200,
        "text/html",
        getClockPage());
}

void handleDisplayClock()
{
    displayMode = DISPLAY_CLOCK;
    display->setBrightness8(colourMode == MODE_MANUAL ? manualBrightness : DISPLAY_BRIGHTNESS);
    forceClockRedraw = true;

    server.send(
        200,
        "text/html",
        getClockPage());
}

void handleDisplayArrivals()
{
    displayMode = DISPLAY_ARRIVALS;
    display->setBrightness8(colourMode == MODE_MANUAL ? manualBrightness : DISPLAY_BRIGHTNESS);
    updateArrivalText();
    forceClockRedraw = true;

    server.send(
        200,
        "text/html",
        getArrivalsPage());
}

void handleDisplayFullScroll()
{
    displayMode = DISPLAY_FULL_SCROLL;
    display->setBrightness8(colourMode == MODE_MANUAL ? manualBrightness : DISPLAY_BRIGHTNESS);
    fullScreenTextX = PANEL_WIDTH;
    forceClockRedraw = true;

    server.send(
        200,
        "text/html",
        getFullTextPage());
}

void handleDisplayMatrixRain()
{
    displayMode = DISPLAY_MATRIX_RAIN;
    display->setBrightness8(120);
    resetMatrixRain();
    forceClockRedraw = true;

    server.send(
        200,
        "text/html",
        getMatrixRainPage());
}

void handleDisplayPoop()
{
    displayMode = DISPLAY_POOP;
    display->setBrightness8(120);
    forceClockRedraw = true;

    server.send(
        200,
        "text/html",
        getPoopPage());
}

void handleDisplayHacked()
{
    displayMode = DISPLAY_HACKED;
    display->setBrightness8(160);
    forceClockRedraw = true;

    server.send(
        200,
        "text/html",
        getHackedPage());
}

String cleanTeamCode(
    String code)
{
    code.trim();
    code.toUpperCase();

    if (code.length() > 3)
    {
        code.remove(3);
    }

    while (code.length() < 3)
    {
        code += " ";
    }

    return code;
}

void handleDisplayBaseball()
{
    displayMode = DISPLAY_BASEBALL;
    display->setBrightness8(colourMode == MODE_MANUAL ? manualBrightness : DISPLAY_BRIGHTNESS);
    forceClockRedraw = true;

    server.send(
        200,
        "text/html",
        getBaseballPage());
}

void handleBaseball()
{
    if (server.method() != HTTP_POST)
    {
        server.send(200, "text/html", getBaseballPage());
        return;
    }
    if (server.hasArg("away"))
    {
        baseballAwayCode = cleanTeamCode(server.arg("away"));
    }

    if (server.hasArg("home"))
    {
        baseballHomeCode = cleanTeamCode(server.arg("home"));
    }

    if (server.hasArg("awayRuns"))
    {
        baseballAwayRuns = constrain(server.arg("awayRuns").toInt(), 0, 99);
    }

    if (server.hasArg("homeRuns"))
    {
        baseballHomeRuns = constrain(server.arg("homeRuns").toInt(), 0, 99);
    }

    if (server.hasArg("inning"))
    {
        baseballInning = constrain(server.arg("inning").toInt(), 1, 99);
    }

    if (server.hasArg("balls"))
    {
        baseballBalls = constrain(server.arg("balls").toInt(), 0, 3);
    }

    if (server.hasArg("strikes"))
    {
        baseballStrikes = constrain(server.arg("strikes").toInt(), 0, 2);
    }

    if (server.hasArg("half"))
    {
        baseballTopInning = server.arg("half") != "bottom";
    }

    if (server.hasArg("nextHalf"))
    {
        if (baseballTopInning)
        {
            baseballTopInning = false;
        }
        else
        {
            baseballTopInning = true;
            baseballInning = constrain(baseballInning + 1, 1, 99);
        }
    }

    if (server.hasArg("awayRunsDelta"))
    {
        baseballAwayRuns = constrain(baseballAwayRuns + server.arg("awayRunsDelta").toInt(), 0, 99);
    }

    if (server.hasArg("homeRunsDelta"))
    {
        baseballHomeRuns = constrain(baseballHomeRuns + server.arg("homeRunsDelta").toInt(), 0, 99);
    }

    if (server.hasArg("ballsDelta"))
    {
        baseballBalls = constrain(baseballBalls + server.arg("ballsDelta").toInt(), 0, 3);
    }

    if (server.hasArg("strikesDelta"))
    {
        baseballStrikes = constrain(baseballStrikes + server.arg("strikesDelta").toInt(), 0, 2);
    }

    if (server.hasArg("ballsReset"))
    {
        baseballBalls = 0;
    }

    if (server.hasArg("strikesReset"))
    {
        baseballStrikes = 0;
    }

    baseballRunnerFirst = server.hasArg("runner1");
    baseballRunnerSecond = server.hasArg("runner2");
    baseballRunnerThird = server.hasArg("runner3");

    if (server.hasArg("homerun"))
    {
        homerunAnimationActive = true;
        homerunAnimationStart = millis();
    }

    displayMode = DISPLAY_BASEBALL;
    display->setBrightness8(colourMode == MODE_MANUAL ? manualBrightness : DISPLAY_BRIGHTNESS);
    forceClockRedraw = true;

    server.sendHeader("Location", "/baseball");
    server.send(303, "text/plain", "");
}

void handleFullScroll()
{
    if (server.hasArg("text"))
    {
        fullScreenScrollingText = server.arg("text");

        if (fullScreenScrollingText.length() > 120)
        {
            fullScreenScrollingText.remove(120);
        }
    }

    if (server.hasArg("speed"))
    {
        scrollSpeed = constrain(server.arg("speed").toInt(), 20, 250);
    }

    displayMode = DISPLAY_FULL_SCROLL;
    display->setBrightness8(colourMode == MODE_MANUAL ? manualBrightness : DISPLAY_BRIGHTNESS);
    fullScreenTextX = PANEL_WIDTH;
    forceClockRedraw = true;

    server.send(
        200,
        "text/html",
        getFullTextPage());
}

void handleMessage()
{
    if (server.hasArg("text"))
    {
        customScrollingText = server.arg("text");

        if (customScrollingText.length() > 120)
        {
            customScrollingText.remove(120);
        }

        if (server.hasArg("speed"))
        {
            scrollSpeed = constrain(server.arg("speed").toInt(), 20, 250);
        }

        messageMode = MESSAGE_CUSTOM;
        scrollingTextX = PANEL_WIDTH;
        forceClockRedraw = true;
    }

    server.send(
        200,
        "text/html",
        getClockPage());
}

void handleScrollSpeed()
{
    if (server.hasArg("speed"))
    {
        scrollSpeed = constrain(server.arg("speed").toInt(), 20, 250);
        forceClockRedraw = true;
    }

    server.send(
        200,
        "text/plain",
        "OK");
}

void handleClockWeatherIcon()
{
    if (server.hasArg("enabled"))
    {
        showClockWeatherIcon = server.arg("enabled").toInt() == 1;

        if (showClockWeatherIcon)
        {
            updateWeatherText();
        }

        forceClockRedraw = true;
    }

    server.send(
        200,
        "text/plain",
        "OK");
}

void handleMessageCustom()
{
    messageMode = MESSAGE_CUSTOM;
    scrollingTextX = PANEL_WIDTH;
    forceClockRedraw = true;

    server.send(
        200,
        "text/html",
        getClockPage());
}

void handleMessageNone()
{
    messageMode = MESSAGE_NONE;
    scrollingTextX = PANEL_WIDTH;
    forceClockRedraw = true;

    server.send(
        200,
        "text/html",
        getClockPage());
}

void handleMessageWeather()
{
    messageMode = MESSAGE_WEATHER;
    updateWeatherText();
    scrollingTextX = PANEL_WIDTH;
    forceClockRedraw = true;

    server.send(
        200,
        "text/html",
        getClockPage());
}

void handleMessageTrams()
{
    messageMode = MESSAGE_TRAMS;
    updateTramText();
    scrollingTextX = PANEL_WIDTH;
    forceClockRedraw = true;

    server.send(
        200,
        "text/html",
        getClockPage());
}

void setupWebServer()
{
    server.on("/", handleHomePage);
    server.on("/manual", handleManualMode);
    server.on("/auto", handleAutoMode);
    server.on("/display-clock", handleDisplayClock);
    server.on("/display-arrivals", handleDisplayArrivals);
    server.on("/display-full-scroll", handleDisplayFullScroll);
    server.on("/display-matrix-rain", handleDisplayMatrixRain);
    server.on("/display-poop", handleDisplayPoop);
    server.on("/display-hacked", handleDisplayHacked);
    server.on("/display-baseball", handleDisplayBaseball);
    server.on("/display-halloween", handleDisplayHalloween);
    server.on("/halloween", HTTP_GET, handleHalloween);
    server.on("/halloween", HTTP_POST, handleHalloween);
    server.on("/baseball", HTTP_GET, handleBaseball);
    server.on("/baseball", HTTP_POST, handleBaseball);
    server.on("/full-scroll", handleFullScroll);
    server.on("/message", handleMessage);
    server.on("/scroll-speed", handleScrollSpeed);
    server.on("/clock-weather-icon", handleClockWeatherIcon);
    server.on("/message-none", handleMessageNone);
    server.on("/message-custom", handleMessageCustom);
    server.on("/message-weather", handleMessageWeather);
    server.on("/message-trams", handleMessageTrams);

    server.begin();

    Serial.println("Web controls ready; the Wi-Fi address will appear when connected");
}

void setupDisplay()
{
    HUB75_I2S_CFG::i2s_pins pins = {
        R1_PIN,
        G1_PIN,
        B1_PIN,
        R2_PIN,
        G2_PIN,
        B2_PIN,
        A_PIN,
        B_PIN,
        C_PIN,
        D_PIN,
        E_PIN,
        LAT_PIN,
        OE_PIN,
        CLK_PIN};

    HUB75_I2S_CFG mxconfig(
        PANEL_WIDTH,
        PANEL_HEIGHT,
        PANEL_CHAIN,
        pins);

    display = new MatrixPanel_I2S_DMA(mxconfig);
    display->setBrightness8(DISPLAY_BRIGHTNESS);

    if (!display->begin())
    {
        Serial.println("Display failed to start");

        while (true)
        {
            delay(1000);
        }
    }

    display->clearScreen();
}

int blendColourValue(
    int startValue,
    int endValue,
    int step,
    int totalSteps)
{
    return startValue + ((endValue - startValue) * step) / totalSteps;
}

uint16_t getClockColour(
    const struct tm &now)
{
    if (colourMode == MODE_MANUAL)
    {
        return display->color565(
            manualRed,
            manualGreen,
            manualBlue);
    }

    const int morningStart = 5 * 60 + 30;
    const int morningEnd = 6 * 60 + 30;
    const int eveningStart = 20 * 60 + 30;
    const int eveningEnd = 21 * 60 + 30;
    const int transitionLength = 60 * 60;

    int secondsSinceMidnight =
        now.tm_hour * 3600 + now.tm_min * 60 + now.tm_sec;

    int minutesSinceMidnight =
        now.tm_hour * 60 + now.tm_min;

    int red = DAY_RED;
    int green = DAY_GREEN;
    int blue = DAY_BLUE;

    if (minutesSinceMidnight >= eveningStart && minutesSinceMidnight < eveningEnd)
    {
        int step = secondsSinceMidnight - eveningStart * 60;

        red = blendColourValue(DAY_RED, NIGHT_RED, step, transitionLength);
        green = blendColourValue(DAY_GREEN, NIGHT_GREEN, step, transitionLength);
        blue = blendColourValue(DAY_BLUE, NIGHT_BLUE, step, transitionLength);
    }
    else if (minutesSinceMidnight >= morningStart && minutesSinceMidnight < morningEnd)
    {
        int step = secondsSinceMidnight - morningStart * 60;

        red = blendColourValue(NIGHT_RED, DAY_RED, step, transitionLength);
        green = blendColourValue(NIGHT_GREEN, DAY_GREEN, step, transitionLength);
        blue = blendColourValue(NIGHT_BLUE, DAY_BLUE, step, transitionLength);
    }
    else if (minutesSinceMidnight >= eveningEnd || minutesSinceMidnight < morningStart)
    {
        red = NIGHT_RED;
        green = NIGHT_GREEN;
        blue = NIGHT_BLUE;
    }

    return display->color565(red, green, blue);
}

bool isRainWeather(
    int weatherCode)
{
    return (weatherCode >= 51 && weatherCode <= 67) || (weatherCode >= 80 && weatherCode <= 82) || weatherCode >= 95;
}

bool isFogWeather(
    int weatherCode)
{
    return weatherCode == 45 || weatherCode == 48;
}

void drawClockWeatherIcon(
    const struct tm &now)
{
    display->fillRect(
        0,
        22,
        13,
        10,
        display->color565(0, 0, 0));

    if (currentWeatherCode < 0)
    {
        display->setTextSize(1);
        display->setTextColor(display->color565(100, 100, 100));
        display->setCursor(4, 24);
        display->print("?");
    }
    else if ((currentWeatherCode >= 71 && currentWeatherCode <= 77) ||
             currentWeatherCode == 85 || currentWeatherCode == 86)
    {
        uint16_t snow = display->color565(190, 220, 255);
        display->drawFastHLine(2, 27, 9, snow);
        display->drawFastVLine(6, 23, 9, snow);
        display->drawLine(3, 24, 9, 30, snow);
        display->drawLine(3, 30, 9, 24, snow);
    }
    else if (currentWeatherCode >= 1 && currentWeatherCode <= 3)
    {
        uint16_t cloud = display->color565(150, 170, 190);
        display->fillCircle(4, 27, 2, cloud);
        display->fillCircle(8, 26, 3, cloud);
        display->fillRect(2, 27, 10, 3, cloud);
    }
    else if (isRainWeather(currentWeatherCode))
    {
        uint16_t cloud = display->color565(120, 160, 180);
        uint16_t rain = display->color565(0, 150, 255);

        display->fillCircle(4, 25, 2, cloud);
        display->fillCircle(8, 25, 3, cloud);
        display->fillRect(3, 25, 8, 3, cloud);
        display->drawPixel(4, 30, rain);
        display->drawPixel(7, 31, rain);
        display->drawPixel(10, 30, rain);
    }
    else if (isFogWeather(currentWeatherCode))
    {
        uint16_t fog = display->color565(120, 140, 150);

        display->drawFastHLine(1, 24, 11, fog);
        display->drawFastHLine(3, 27, 9, fog);
        display->drawFastHLine(1, 30, 11, fog);
    }
    else if (now.tm_hour >= 7 && now.tm_hour < 19)
    {
        uint16_t sun = display->color565(255, 210, 0);

        display->fillCircle(6, 27, 3, sun);
        display->drawPixel(6, 22, sun);
        display->drawPixel(6, 31, sun);
        display->drawPixel(1, 27, sun);
        display->drawPixel(11, 27, sun);
        display->drawPixel(3, 24, sun);
        display->drawPixel(9, 24, sun);
        display->drawPixel(3, 30, sun);
        display->drawPixel(9, 30, sun);
    }
    else
    {
        uint16_t moon = display->color565(180, 190, 255);

        display->fillCircle(6, 27, 4, moon);
        display->fillCircle(8, 25, 4, display->color565(0, 0, 0));
    }
}

void drawClock()
{
    struct tm now;
    static int lastDisplayedMinute = -1;
    static bool lastColonVisible = false;
    static bool waitingForTime = false;
    static bool waitingForWiFi = false;

    if (!readLocalTime(&now))
    {
        bool offline = WiFi.status() != WL_CONNECTED;
        if (forceClockRedraw || !waitingForTime || waitingForWiFi != offline)
        {
            display->clearScreen();
            display->setTextWrap(false);
            display->setTextSize(1);
            display->setTextColor(display->color565(DAY_RED, DAY_GREEN, DAY_BLUE));
            display->setCursor(2, 6);
            display->print(offline ? "Wi-Fi..." : "Time...");
            display->setCursor(2, 19);
            display->print("Please wait");
        }
        forceClockRedraw = false;
        waitingForTime = true;
        waitingForWiFi = offline;
        return;
    }
    if (waitingForTime) forceClockRedraw = true;
    waitingForTime = false;

    bool colonVisible = (millis() % 1000 >= 200);
    bool scrollMoved = false;
    String activeScrollingText = getActiveScrollingText();

    if (activeScrollingText.length() > 0 && millis() - lastScrollStep >= (unsigned long)scrollSpeed)
    {
        lastScrollStep = millis();
        scrollingTextX--;
        scrollMoved = true;

        int textWidth = activeScrollingText.length() * 6;

        if (scrollingTextX < -textWidth)
        {
            scrollingTextX = PANEL_WIDTH;
        }
    }

    if (!forceClockRedraw && !scrollMoved && now.tm_min == lastDisplayedMinute && colonVisible == lastColonVisible)
    {
        return;
    }

    forceClockRedraw = false;
    lastDisplayedMinute = now.tm_min;
    lastColonVisible = colonVisible;

    uint16_t clockColour = getClockColour(now);

    char timeText[6];

    if (colonVisible)
    {
        sprintf(
            timeText,
            "%02d:%02d",
            now.tm_hour,
            now.tm_min);
    }
    else
    {
        sprintf(
            timeText,
            "%02d %02d",
            now.tm_hour,
            now.tm_min);
    }

    display->clearScreen();
    display->setTextWrap(false);
    display->setTextSize(2);
    display->setTextColor(clockColour);
    display->setCursor(2, 5);
    display->print(timeText);

    if (activeScrollingText.length() > 0)
    {
        display->setTextSize(1);
        display->setCursor(scrollingTextX, 24);
        display->print(activeScrollingText);
    }

    if (showClockWeatherIcon)
    {
        drawClockWeatherIcon(now);
    }
}

void drawArrivals()
{
    if (!forceClockRedraw)
    {
        return;
    }

    forceClockRedraw = false;

    display->clearScreen();
    display->setTextWrap(false);
    display->setTextSize(1);

    for (int row = 0; row < 4; row++)
    {
        int y = row * 8;

        if (arrivalNumbers[row].length() == 0)
        {
            display->setTextColor(display->color565(0, 180, 255));
            display->setCursor(1, y);
            display->print(arrivalRows[row]);
            continue;
        }

        drawVehicleIcon(0, y, arrivalTypes[row]);

        display->setTextColor(display->color565(255, 255, 255));
        display->setCursor(8, y);
        display->print(arrivalNumbers[row]);

        if (isBucheggplatzDirection(arrivalDestinations[row]))
        {
            drawSpiderIcon(23, y);
        }
        else
        {
            drawCannonIcon(23, y);
        }

        display->setTextColor(
            arrivalLate[row]
                ? display->color565(255, 0, 0)
                : display->color565(0, 100, 255));
        display->setCursor(34, y);
        display->print(arrivalTimes[row]);
    }
}

void drawBaseCircle(
    int x,
    int y,
    bool occupied)
{
    uint16_t baseColour = display->color565(255, 210, 0);

    if (occupied)
    {
        display->fillCircle(x, y, 2, baseColour);
    }
    else
    {
        display->drawCircle(x, y, 2, baseColour);
    }
}

void drawIndicatorDots(
    int x,
    int y,
    int count,
    int maximum,
    uint16_t activeColour)
{
    uint16_t emptyColour = display->color565(45, 45, 45);

    for (int dot = 0; dot < maximum; dot++)
    {
        display->fillCircle(
            x + dot * 5,
            y,
            1,
            dot < count ? activeColour : emptyColour);
    }
}

void drawInningArrow(
    int x,
    int y,
    bool pointsUp,
    uint16_t colour)
{
    if (pointsUp)
    {
        display->fillTriangle(x + 3, y, x, y + 5, x + 6, y + 5, colour);
    }
    else
    {
        display->fillTriangle(x, y, x + 6, y, x + 3, y + 5, colour);
    }
}

void drawBaseballScoreboard()
{
    if (!forceClockRedraw)
    {
        return;
    }

    forceClockRedraw = false;

    uint16_t awayColour = display->color565(0, 110, 255);
    uint16_t homeColour = display->color565(0, 220, 70);
    uint16_t white = display->color565(255, 255, 255);
    uint16_t labelColour = display->color565(120, 120, 120);

    display->clearScreen();
    display->setTextWrap(false);
    display->setTextSize(1);

    display->setTextColor(awayColour);
    display->setCursor(0, 0);
    display->print(baseballAwayCode);
    display->setCursor(24, 0);
    display->print(baseballAwayRuns);

    display->setTextColor(homeColour);
    display->setCursor(0, 8);
    display->print(baseballHomeCode);
    display->setCursor(24, 8);
    display->print(baseballHomeRuns);

    display->setTextColor(labelColour);
    display->setCursor(0, 18);
    display->print("IN");
    display->setTextColor(white);
    display->setCursor(14, 18);
    display->print(baseballInning);
    drawInningArrow(26, 19, baseballTopInning, white);

    drawBaseCircle(51, 11, baseballRunnerSecond);
    drawBaseCircle(45, 17, baseballRunnerThird);
    drawBaseCircle(57, 17, baseballRunnerFirst);

    display->setTextColor(labelColour);
    display->setCursor(0, 26);
    display->print("B");
    drawIndicatorDots(10, 29, baseballBalls, 3, display->color565(0, 220, 70));

    display->setCursor(30, 26);
    display->print("S");
    drawIndicatorDots(40, 29, baseballStrikes, 2, display->color565(255, 40, 40));
}

void drawFireworkBurst(
    int centerX,
    int centerY,
    int radius,
    uint16_t colour)
{
    int points[9][2] = {
        {centerX, centerY},
        {centerX + radius, centerY},
        {centerX - radius, centerY},
        {centerX, centerY + radius},
        {centerX, centerY - radius},
        {centerX + radius / 2, centerY + radius / 2},
        {centerX - radius / 2, centerY + radius / 2},
        {centerX + radius / 2, centerY - radius / 2},
        {centerX - radius / 2, centerY - radius / 2}};

    for (int point = 0; point < 9; point++)
    {
        if (points[point][0] >= 0 && points[point][0] < PANEL_WIDTH && points[point][1] >= 0 && points[point][1] < PANEL_HEIGHT)
        {
            display->drawPixel(points[point][0], points[point][1], colour);
        }
    }
}

void drawHomeRunAnimation()
{
    unsigned long elapsed = millis() - homerunAnimationStart;

    if (elapsed >= HOMERUN_ANIMATION_LENGTH)
    {
        homerunAnimationActive = false;
        forceClockRedraw = true;
        drawBaseballScoreboard();
        return;
    }

    static unsigned long lastFrame = 0;
    if (millis() - lastFrame < 33) return;
    lastFrame = millis();

    uint16_t white = display->color565(255, 255, 255);
    uint16_t red = display->color565(255, 40, 40);
    uint16_t yellow = display->color565(255, 210, 0);
    uint16_t blue = display->color565(0, 130, 255);
    uint16_t green = display->color565(0, 220, 70);

    int ballX = 7 + (elapsed * 54UL) / HOMERUN_ANIMATION_LENGTH;
    int ballY = 26 - (elapsed * 22UL) / HOMERUN_ANIMATION_LENGTH;
    int trailX = ballX - 6;
    int sparkleRadius = 1 + ((elapsed / 180) % 8);

    display->clearScreen();
    display->setTextWrap(false);
    display->setTextSize(1);
    display->setTextColor(yellow);
    display->setCursor(2, 1);
    display->print("HR!");

    display->drawLine(
        max(0, trailX),
        min(PANEL_HEIGHT - 1, ballY + 4),
        ballX,
        ballY,
        red);
    display->fillCircle(ballX, ballY, 2, white);
    display->drawPixel(ballX - 1, ballY, red);
    display->drawPixel(ballX + 1, ballY, red);

    drawFireworkBurst(48, 8, sparkleRadius, red);
    drawFireworkBurst(35, 18, 1 + ((elapsed / 140) % 6), blue);
    drawFireworkBurst(56, 23, 1 + ((elapsed / 220) % 5), green);
}

void drawVehicleIcon(
    int x,
    int y,
    String vehicleType)
{
    uint16_t vehicleColour = display->color565(0, 180, 255);
    vehicleType.toUpperCase();
    bool isTram = vehicleType == "T" || vehicleType == "TRAM";

    display->drawRect(x, y + 1, 6, 5, vehicleColour);
    display->drawPixel(x + 1, y + 6, vehicleColour);
    display->drawPixel(x + 4, y + 6, vehicleColour);

    if (isTram)
    {
        display->drawFastHLine(x + 1, y, 4, vehicleColour);
        display->drawPixel(x + 2, y + 3, vehicleColour);
        display->drawPixel(x + 3, y + 3, vehicleColour);
    }
    else
    {
        display->fillRect(x + 1, y + 2, 4, 2, vehicleColour);
    }
}

void drawSpiderIcon(
    int x,
    int y)
{
    uint16_t spiderRed = display->color565(255, 0, 0);

    display->fillCircle(x + 3, y + 4, 2, spiderRed);
    display->drawPixel(x, y + 1, spiderRed);
    display->drawPixel(x + 1, y + 2, spiderRed);
    display->drawPixel(x + 6, y + 1, spiderRed);
    display->drawPixel(x + 5, y + 2, spiderRed);
    display->drawPixel(x, y + 6, spiderRed);
    display->drawPixel(x + 1, y + 5, spiderRed);
    display->drawPixel(x + 6, y + 6, spiderRed);
    display->drawPixel(x + 5, y + 5, spiderRed);
}

void drawCannonIcon(
    int x,
    int y)
{
    uint16_t cannonGrey = display->color565(130, 130, 130);
    uint16_t cannonSpark = display->color565(255, 150, 0);

    display->fillRect(x + 1, y + 3, 4, 3, cannonGrey);
    display->drawPixel(x + 5, y + 2, cannonGrey);
    display->drawPixel(x + 6, y + 1, cannonSpark);
    display->drawPixel(x + 1, y + 6, cannonGrey);
    display->drawPixel(x + 4, y + 6, cannonGrey);
}

void drawFullScreenScroll()
{
    if (fullScreenScrollingText.length() == 0)
    {
        if (forceClockRedraw) display->clearScreen();
        forceClockRedraw = false;
        return;
    }

    if (millis() - lastFullScreenScrollStep < (unsigned long)scrollSpeed)
    {
        return;
    }

    lastFullScreenScrollStep = millis();
    fullScreenTextX--;

    int textWidth = fullScreenScrollingText.length() * 12;

    if (fullScreenTextX < -textWidth)
    {
        fullScreenTextX = PANEL_WIDTH;
    }

    struct tm now;
    uint16_t textColour = display->color565(
        colourMode == MODE_MANUAL ? manualRed : DAY_RED,
        colourMode == MODE_MANUAL ? manualGreen : DAY_GREEN,
        colourMode == MODE_MANUAL ? manualBlue : DAY_BLUE);

    if (readLocalTime(&now))
    {
        textColour = getClockColour(now);
    }

    display->clearScreen();
    display->setTextWrap(false);
    display->setTextSize(2);
    display->setTextColor(textColour);
    display->setCursor(fullScreenTextX, 9);
    display->print(fullScreenScrollingText);
}

void drawHalloweenSymbol(int x, int y, bool skull, uint16_t colour)
{
    // Ten-pixel-wide sprites fit beside the arrow, above the scrolling text.
    static const uint16_t pumpkinRows[12] = {
        0b0000010000,
        0b0000110000,
        0b0011111100,
        0b0111111110,
        0b1111111111,
        0b1100110011,
        0b1100110011,
        0b1111001111,
        0b1111111111,
        0b1100000011,
        0b0111111110,
        0b0011111100};
    static const uint16_t skullRows[12] = {
        0b0011111100,
        0b0111111110,
        0b1111111111,
        0b1100110011,
        0b1100110011,
        0b1111111111,
        0b1111001111,
        0b0111111110,
        0b0011111100,
        0b0010101000,
        0b0011111100,
        0b0000000000};
    const uint16_t *rows = skull ? skullRows : pumpkinRows;
    for (int row = 0; row < 12; ++row)
    {
        for (int column = 0; column < 10; ++column)
        {
            if (rows[row] & (1U << (9 - column)))
            {
                display->drawPixel(x + column, y + row, colour);
            }
        }
    }
}

uint16_t halloweenGlitchColour(int index)
{
    if (!halloweenEffects.colours) return display->color565(255, 128, 0);
    switch (index % 4)
    {
    case 0: return display->color565(220, 0, 180);
    case 1: return display->color565(0, 200, 220);
    case 2: return display->color565(90, 220, 0);
    default: return display->color565(255, 100, 0);
    }
}

void drawHalloweenArrow(int dx, int dy, uint16_t colour)
{
    // Clip a scrolling arrow at the panel edges, then let it re-enter opposite.
    if (16 + dx < 0 || 47 + dx >= PANEL_WIDTH)
    {
        for (int y = 0; y < 15; ++y)
        {
            for (int x = 0; x < 32; ++x)
            {
                int shapeX = halloweenPointsRight ? x : 31 - x;
                int distanceFromMiddle = y > 7 ? y - 7 : 7 - y;
                bool shaft = shapeX >= 1 && shapeX <= 23 && y >= 5 && y <= 9;
                bool head = shapeX >= 22 && distanceFromMiddle * 9 <= (31 - shapeX) * 7;
                int panelX = 16 + dx + x;
                int panelY = dy + y;
                if ((shaft || head) && panelX >= 0 && panelX < PANEL_WIDTH &&
                    panelY >= 0 && panelY < PANEL_HEIGHT)
                {
                    display->drawPixel(panelX, panelY, colour);
                }
            }
        }
        return;
    }
    if (halloweenPointsRight)
    {
        display->fillRect(17 + dx, 5 + dy, 23, 5, colour);
        display->fillTriangle(38 + dx, dy, 38 + dx, 14 + dy, 47 + dx, 7 + dy, colour);
    }
    else
    {
        display->fillRect(24 + dx, 5 + dy, 23, 5, colour);
        display->fillTriangle(25 + dx, dy, 25 + dx, 14 + dy, 16 + dx, 7 + dy, colour);
    }
}

void drawHalloweenSkeleton(int centerX, unsigned long elapsed, int offset)
{
    int pose = (elapsed / 180 + offset) % 4;
    int bounce = pose % 2;
    int sway = pose < 2 ? -1 : 1;
    int x = centerX + sway;
    uint16_t bones = halloweenGlitchColour((elapsed / 720 + offset) % 4);
    uint16_t black = display->color565(0, 0, 0);

    display->fillRoundRect(x - 4, 1 + bounce, 9, 8, 2, bones);
    display->fillRect(x - 2, 8 + bounce, 5, 2, bones);
    display->fillRect(x - 2, 3 + bounce, 2, 2, black);
    display->fillRect(x + 1, 3 + bounce, 2, 2, black);
    display->drawPixel(x, 6 + bounce, black);
    display->drawPixel(x - 1, 9 + bounce, black);
    display->drawPixel(x + 1, 9 + bounce, black);

    display->drawLine(x, 10 + bounce, x, 20 + bounce, bones);
    display->drawFastHLine(x - 3, 13 + bounce, 7, bones);
    display->drawFastHLine(x - 3, 16 + bounce, 7, bones);
    display->drawFastHLine(x - 3, 20 + bounce, 7, bones);

    int leftHand = pose < 2 ? 7 : 19;
    int rightHand = pose < 2 ? 19 : 7;
    display->drawLine(x - 2, 12 + bounce, x - 6, 14 + bounce, bones);
    display->drawLine(x - 6, 14 + bounce, x - 9, leftHand + bounce, bones);
    display->drawLine(x + 2, 12 + bounce, x + 6, 14 + bounce, bones);
    display->drawLine(x + 6, 14 + bounce, x + 9, rightHand + bounce, bones);

    int leftFoot = x - (pose % 2 ? 3 : 7);
    int rightFoot = x + (pose % 2 ? 7 : 3);
    display->drawLine(x - 2, 21 + bounce, x - 4, 25, bones);
    display->drawLine(x - 4, 25, leftFoot, 29, bones);
    display->drawLine(x + 2, 21 + bounce, x + 4, 25, bones);
    display->drawLine(x + 4, 25, rightFoot, 29, bones);
    display->drawFastHLine(leftFoot - 1, 30, 3, bones);
    display->drawFastHLine(rightFoot - 1, 30, 3, bones);
}

void drawHalloweenGlitchScreen(unsigned long /*elapsed*/)
{
    for (int band = 0; band < 8; ++band)
    {
        display->fillRect(random(0, 18), band * 4, random(20, 47), 2,
                          halloweenGlitchColour(random(0, 4)));
    }
    for (int dot = 0; dot < 70; ++dot)
    {
        display->drawPixel(random(0, PANEL_WIDTH), random(0, PANEL_HEIGHT),
                           halloweenGlitchColour(random(0, 4)));
    }
    // A quiet black backing keeps the surprise readable through the noise.
    display->fillRect(4, 7, 56, 18, display->color565(0, 0, 0));
    display->setTextWrap(false);
    display->setTextSize(2);
    display->setTextColor(display->color565(255, 128, 0));
    display->setCursor(8, 9);
    display->print("BOO!");
}

void resetHalloweenBursts()
{
    for (int i = 0; i < HALLOWEEN_BURST_COUNT; ++i) halloweenBursts[i] = HalloweenBurst();
}

void updateHalloweenBursts(unsigned long elapsed, int level, bool dancing)
{
    // Independent clocks prevent a shared beat or a synchronized burst at stage changes.
    static const int gapMin[10] = {0, 900, 700, 500, 380, 260, 180, 100, 60, 20};
    static const int gapMax[10] = {0, 4200, 3400, 2800, 2400, 2000, 1600, 1200, 650, 240};
    static const int durationMin[10] = {0, 50, 60, 70, 80, 90, 100, 120, 150, 220};
    static const int durationMax[10] = {0, 160, 200, 240, 280, 320, 360, 420, 480, 600};
    uint32_t now = uint32_t(elapsed);
    for (int i = 0; i < HALLOWEEN_BURST_COUNT; ++i)
    {
        HalloweenBurst &burst = halloweenBursts[i];
        int intensity = i >= BURST_DANCE_CORNERS ? (dancing ? 2 : 0) : level;
        if (intensity == 0)
        {
            burst = HalloweenBurst();
            continue;
        }
        if (!burst.initialized)
        {
            burst.initialized = true;
            burst.waitStarted = now;
            burst.wait = random(20, gapMax[intensity] + 1);
        }
        else if (burst.active)
        {
            if (uint32_t(now - burst.started) >= burst.duration)
            {
                burst.active = false;
                burst.waitStarted = now;
                burst.wait = random(gapMin[intensity], gapMax[intensity] + 1);
            }
        }
        else if (uint32_t(now - burst.waitStarted) >= burst.wait)
        {
            burst.active = true;
            burst.started = now;
            burst.duration = random(durationMin[intensity], durationMax[intensity] + 1);
        }
    }
}

int halloweenGlitchLevel(unsigned long elapsed)
{
    unsigned long phase = elapsed % HALLOWEEN_CYCLE_MS;
    // Ten stages: the early stages linger, while the final stages accelerate.
    if (phase >= HALLOWEEN_BOO_START) return 0;
    for (int stage = 0; stage < 10; ++stage)
    {
        if (phase < HALLOWEEN_STAGE_ENDS[stage]) return stage;
    }
    return 0;
}

void drawHalloweenStaticBoxes(unsigned long /*elapsed*/, int level)
{
    if (!halloweenEffects.staticBoxes || level == 0) return;
    if (!halloweenBursts[BURST_BOXES].active) return;
    static const uint8_t greys[] = {0, 45, 110, 180, 255};
    int boxes = level >= 6 ? 2 : 1;
    for (int box = 0; box < boxes; ++box)
    {
        // Even at maximum intensity these are small patches, not a screen fill.
        int width = 8 + level * 4 / 3 + box * 2;
        int height = 4 + level * 8 / 9;
        unsigned long burst = halloweenBursts[BURST_BOXES].started;
        int x = (burst * 17UL + box * 29UL) % (PANEL_WIDTH - width + 1);
        int y = (burst * 11UL + box * 13UL) % (PANEL_HEIGHT - height + 1);
        for (int row = 0; row < height; ++row)
        {
            for (int column = 0; column < width; ++column)
            {
                uint8_t grey = greys[random(0, 5)];
                display->drawPixel(x + column, y + row, display->color565(grey, grey, grey));
            }
        }
    }
}

void drawHalloweenInterference(unsigned long elapsed)
{
    int level = halloweenGlitchLevel(elapsed);
    if (level == 0) return;
    // Each stage raises both the density and the time spent glitching.
    bool staticActive = halloweenBursts[BURST_STATIC].active;
    if (halloweenEffects.staticNoise && staticActive)
    {
        static const int density[10] = {0, 15, 30, 55, 90, 140, 220, 350, 550, 850};
        int dots = density[level];
        for (int dot = 0; dot < dots; ++dot)
        {
            uint16_t noise = dot % 4 == 0
                ? halloweenGlitchColour((dot + elapsed / 80) % 4)
                : display->color565(90, 30, 8);
            display->drawPixel(random(0, PANEL_WIDTH), random(0, PANEL_HEIGHT), noise);
        }
    }

    bool linesActive = level >= 3 && halloweenBursts[BURST_LINES].active;
    if (halloweenEffects.scanlines && linesActive)
    {
        uint16_t glitch = halloweenGlitchColour((elapsed / 80) % 4);
        uint16_t black = display->color565(0, 0, 0);
        int scanY = (elapsed / 40) % PANEL_HEIGHT;
        display->drawFastHLine(0, scanY, PANEL_WIDTH, glitch);
        display->drawFastHLine(0, (scanY + 1) % PANEL_HEIGHT, PANEL_WIDTH, black);
        display->drawFastVLine(random(0, PANEL_WIDTH), 0, PANEL_HEIGHT, glitch);
        int lines = 1 + level * level / 5;
        for (int line = 0; line < lines; ++line)
        {
            int x = random(0, 24);
            int width = random(12, PANEL_WIDTH - x + 1);
            display->drawFastHLine(x, random(0, PANEL_HEIGHT), width,
                                   line % 2 ? black : glitch);
        }
    }

    // A second rhythm adds chunky signal tears across the arrow and message.
    bool tearsActive = level >= 4 && halloweenBursts[BURST_TEARS].active;
    if (halloweenEffects.tears && tearsActive)
    {
        int bands = 1 + level * level / 12;
        for (int band = 0; band < bands; ++band)
        {
            int x = random(0, 32);
            int y = random(0, PANEL_HEIGHT - 2);
            int width = random(10, PANEL_WIDTH - x + 1);
            display->fillRect(x, y, width, 2, halloweenGlitchColour(random(0, 4)));
            display->drawFastHLine(0, y + 2, PANEL_WIDTH, display->color565(0, 0, 0));
        }
    }
    drawHalloweenStaticBoxes(elapsed, level);
}

void drawHalloweenDanceInterference()
{
    bool cornerEffects = halloweenEffects.staticNoise || halloweenEffects.staticBoxes ||
                         halloweenEffects.scanlines || halloweenEffects.tears;
    if (cornerEffects && halloweenBursts[BURST_DANCE_CORNERS].active)
    {
        for (int corner = 0; corner < 4; ++corner)
        {
            int x = corner % 2 ? 56 : 0;
            int y = corner / 2 ? 26 : 0;
            for (int dot = 0; dot < 14; ++dot)
            {
                uint8_t grey = random(0, 4) * 65;
                display->drawPixel(x + random(0, 8), y + random(0, 6),
                                   display->color565(grey, grey, grey));
            }
        }
    }
    bool screenEffects = halloweenEffects.staticNoise || halloweenEffects.scanlines || halloweenEffects.tears;
    if (screenEffects && halloweenBursts[BURST_DANCE_SCREEN].active)
    {
        if (halloweenEffects.staticNoise)
        {
            for (int dot = 0; dot < 16; ++dot)
                display->drawPixel(random(0, PANEL_WIDTH), random(0, PANEL_HEIGHT), display->color565(65, 30, 10));
        }
        if (halloweenEffects.scanlines || halloweenEffects.tears)
        {
            for (int line = 0; line < 2; ++line)
                display->drawFastHLine(random(0, 48), random(0, PANEL_HEIGHT), random(5, 17),
                                       halloweenGlitchColour(random(0, 4)));
        }
    }
}

void drawHalloweenTVStatic()
{
    static const uint8_t shades[] = {0, 64, 128, 192, 255};
    for (int y = 0; y < PANEL_HEIGHT; ++y)
    {
        for (int x = 0; x < PANEL_WIDTH; ++x)
        {
            uint8_t grey = shades[random(0, 5)];
            display->drawPixel(x, y, display->color565(grey, grey, grey));
        }
    }
}

bool readHalloweenClock(struct tm *now, unsigned int *milliseconds)
{
    struct timeval timestamp;
    if (gettimeofday(&timestamp, nullptr) != 0 || timestamp.tv_sec < 1577836800) return false;
    *milliseconds = timestamp.tv_usec / 1000;
    return localtime_r(&timestamp.tv_sec, now) != nullptr;
}

void drawHalloweenTinyTime(const char *text, int x, int y, uint16_t colour)
{
    // A slim 3x5 font fits HH:MM:SS.mmm on this 64-pixel-wide panel.
    static const uint16_t digits[10] = {
        0b111101101101111, 0b010110010010111, 0b111001111100111,
        0b111001111001111, 0b101101111001001, 0b111100111001111,
        0b111100111101111, 0b111001001001001, 0b111101111101111,
        0b111101111001111};
    for (const char *character = text; *character; ++character)
    {
        bool separator = *character == ':' || *character == '.';
        for (int row = 0; row < 5; ++row)
        {
            for (int column = 0; column < (separator ? 1 : 3); ++column)
            {
                bool lit = false;
                if (*character >= '0' && *character <= '9')
                    lit = digits[*character - '0'] & (1U << (14 - row * 3 - column));
                else if (*character == '-') lit = row == 2;
                else if (*character == ':') lit = row == 1 || row == 3;
                else if (*character == '.') lit = row == 4;
                int px = x + column, py = y + row;
                if (lit && px >= 0 && px < PANEL_WIDTH && py >= 0 && py < PANEL_HEIGHT)
                    display->drawPixel(px, py, colour);
            }
        }
        x += separator ? 2 : 4;
    }
}

void drawHalloweenClock(bool precise, bool corrupted)
{
    struct tm now;
    unsigned int milliseconds = 0;
    char text[13];
    if (readHalloweenClock(&now, &milliseconds))
    {
        if (precise)
            snprintf(text, sizeof(text), "%02d:%02d:%02d.%03u", now.tm_hour, now.tm_min, now.tm_sec, milliseconds);
        else
            snprintf(text, sizeof(text), "%02d:%02d:%02d", now.tm_hour, now.tm_min, now.tm_sec);
    }
    else
    {
        snprintf(text, sizeof(text), "%s", precise ? "--:--:--.---" : "--:--:--");
    }
    int x = precise ? 11 : 36;
    int y = precise ? 23 : 0;
    uint16_t colour = precise ? display->color565(0, 180, 255) : display->color565(255, 160, 40);
    if (!precise) display->fillRect(35, 0, 29, 6, display->color565(0, 0, 0));
    if (corrupted)
    {
        x += random(-3, 4);
        colour = halloweenGlitchColour(random(0, 4));
        // Occasional missing digits make late clock glitches visible too.
        text[random(0, 8)] = '-';
    }
    drawHalloweenTinyTime(text, x, y, colour);
}

void drawHalloweenRestoring(unsigned long elapsed)
{
    // Match the small, single-pixel lettering used by the startup status screen.
    // Keep this scene calm even when the other Halloween effects are enabled.
    const char *heading;
    const char *detail;
    if (elapsed < 1000UL) { heading = "Restoring"; detail = "Signal..."; }
    else if (elapsed < 2000UL) { heading = "Loading"; detail = "Patterns"; }
    else if (elapsed < 3000UL) { heading = "Checking"; detail = "System OK"; }
    else if (elapsed < 4000UL) { heading = "Syncing"; detail = "Clock..."; }
    else if (elapsed < 4700UL) { heading = "Starting"; detail = "Display..."; }
    else { heading = "Connected"; detail = "Ready"; }
    display->setTextWrap(false);
    display->setTextSize(1);
    display->setTextColor(display->color565(0, 180, 255));
    display->setCursor(3, 1);
    display->print(heading);
    display->setCursor(3, 11);
    display->print(detail);
    if (halloweenEffects.restoreClock) drawHalloweenClock(true, false);
    display->drawFastHLine(2, 30, 60, display->color565(0, 35, 50));
    int progress = elapsed >= 4700UL ? 60 : int(elapsed * 60UL / 4700UL);
    if (progress > 0) display->fillRect(2, 30, progress, 2, display->color565(0, 180, 255));
}

void drawHalloween()
{
    bool textStepDue = millis() - lastHalloweenStep >= (unsigned long)halloweenScrollSpeed;
    if (!halloweenNeedsRedraw && !textStepDue && millis() - lastHalloweenFrame < 40UL)
    {
        return;
    }

    unsigned long elapsed = millis() - halloweenAnimationStart;
    unsigned long scenePhase = elapsed % HALLOWEEN_CYCLE_MS;
    bool screenScene = halloweenEffects.screenGlitch && scenePhase >= HALLOWEEN_BOO_START && scenePhase < HALLOWEEN_DANCE_START;
    bool restoreScene = halloweenEffects.restoring && scenePhase >= HALLOWEEN_RESTORE_START && scenePhase < HALLOWEEN_RESUME_START;
    bool tvStaticScene = halloweenEffects.tvStatic && scenePhase >= HALLOWEEN_TV_START && scenePhase < HALLOWEEN_RESTORE_START;
    bool skeletonScene = halloweenEffects.skeletons && scenePhase >= HALLOWEEN_DANCE_START && scenePhase < HALLOWEEN_TV_START;
    updateHalloweenBursts(elapsed, halloweenGlitchLevel(elapsed), skeletonScene);
    if (screenScene || restoreScene || skeletonScene || tvStaticScene)
    {
        // Pause the message during the surprise, then resume at the same place.
        halloweenNeedsRedraw = false;
        lastHalloweenFrame = millis();
        lastHalloweenStep = millis();
        display->clearScreen();
        if (screenScene)
        {
            drawHalloweenGlitchScreen(elapsed);
        }
        else if (restoreScene)
        {
            drawHalloweenRestoring(scenePhase - HALLOWEEN_RESTORE_START);
        }
        else if (tvStaticScene)
        {
            drawHalloweenTVStatic();
        }
        else
        {
            drawHalloweenDanceInterference();
            // Draw bones last so the corner and screen noise cannot hide the dance.
            drawHalloweenSkeleton(16, scenePhase - HALLOWEEN_DANCE_START, 0);
            drawHalloweenSkeleton(48, scenePhase - HALLOWEEN_DANCE_START, 2);
        }
        return;
    }

    if (!halloweenNeedsRedraw && textStepDue)
    {
        lastHalloweenStep = millis();
        halloweenTextX--;
        if (halloweenArrowScrolls)
        {
            halloweenArrowOffset += halloweenPointsRight ? 1 : -1;
            if (halloweenArrowOffset > 47) halloweenArrowOffset = -48;
            else if (halloweenArrowOffset < -47) halloweenArrowOffset = 48;
        }
        int textWidth = int(halloweenText.length()) * 12;
        if (halloweenTextX <= -textWidth)
        {
            halloweenTextX = PANEL_WIDTH;
        }
    }

    halloweenNeedsRedraw = false;
    lastHalloweenFrame = millis();
    uint16_t orange = display->color565(255, 128, 0);
    display->clearScreen();

    int glitchLevel = halloweenGlitchLevel(elapsed);
    int arrowOffset = halloweenArrowScrolls ? halloweenArrowOffset : 0;
    bool arrowGlitch = halloweenEffects.arrowJumps && glitchLevel > 0 &&
                       halloweenBursts[BURST_ARROW].active;
    if (arrowGlitch)
    {
        int jump = 1 + glitchLevel * glitchLevel / 5;
        int dx = random(-jump, jump + 1);
        int dy = random(0, glitchLevel / 4 + 1);
        drawHalloweenArrow(arrowOffset + dx + 1, dy, halloweenGlitchColour((elapsed / 80) % 4));
        drawHalloweenArrow(arrowOffset + dx, dy, orange);
    }
    else
    {
        drawHalloweenArrow(arrowOffset, 0, orange);
    }

    unsigned long decorationPhase = elapsed % 12000UL;
    if (halloweenEffects.decorations && decorationPhase >= 4000UL && decorationPhase < 6000UL)
    {
        drawHalloweenSymbol(2, 1, false, orange);
    }
    else if (halloweenEffects.decorations && decorationPhase >= 10000UL)
    {
        drawHalloweenSymbol(52, halloweenEffects.mainClock ? 6 : 1, true, orange);
    }

    display->setTextWrap(false);
    display->setTextSize(2);
    bool textGlitch = halloweenEffects.textGlitches && glitchLevel > 0 &&
                      halloweenBursts[BURST_TEXT].active;
    if (textGlitch)
    {
        display->setTextColor(halloweenGlitchColour((elapsed / 80) % 4));
        display->setCursor(halloweenTextX + random(-glitchLevel, glitchLevel + 1), 16);
        display->print(halloweenText);
    }
    display->setTextColor(orange);
    display->setCursor(halloweenTextX, 17);
    if (textGlitch && glitchLevel >= 8)
    {
        // Destroy the rendered signal, preserving the saved message for recovery.
        const char symbols[] = "!?#%/01XZ@$";
        char scrambled[7];
        for (int i = 0; i < 6; ++i) scrambled[i] = symbols[random(0, sizeof(symbols) - 1)];
        scrambled[6] = '\0';
        display->setTextColor(halloweenGlitchColour((elapsed / 40) % 4));
        display->setCursor(random(-6, 7), random(14, 19));
        display->print(scrambled);
    }
    else
    {
        display->print(halloweenText);
    }
    if (textGlitch)
    {
        display->fillRect(random(0, 48), random(20, 30), random(6, 17), 1,
                          display->color565(0, 0, 0));
    }
    if (halloweenEffects.mainClock && glitchLevel >= 6)
    {
        bool corruptClock = (halloweenEffects.textGlitches && halloweenBursts[BURST_TEXT].active) ||
                            (halloweenEffects.arrowJumps && halloweenBursts[BURST_ARROW].active);
        drawHalloweenClock(false, corruptClock);
    }
    drawHalloweenInterference(elapsed);
    // Early-stage noise is underneath the protected clock. Late-stage noise is on top.
    if (halloweenEffects.mainClock && glitchLevel < 6) drawHalloweenClock(false, false);
}

void drawHacked()
{
    if (millis() - lastHackedFrame < 90)
    {
        return;
    }

    lastHackedFrame = millis();

    uint16_t green = display->color565(0, 255, 40);
    uint16_t dimGreen = display->color565(0, 70, 12);
    uint16_t red = display->color565(255, 0, 0);

    display->clearScreen();

    for (int i = 0; i < 90; i++)
    {
        int x = random(1, PANEL_WIDTH - 1);
        int y = random(1, PANEL_HEIGHT - 1);
        display->drawPixel(x, y, random(0, 4) == 0 ? red : dimGreen);
    }

    const char *messages[] = {
        "HACKED",
        "ACCESS",
        "DENIED",
        "OVERRIDE",
        "LOL NOPE"};

    int messageIndex = (millis() / 900) % 5;

    display->setTextWrap(false);
    display->setTextSize(1);
    display->setTextColor(messageIndex == 2 ? red : green);
    display->setCursor(random(0, 9), 4);
    display->print(messages[messageIndex]);

    display->setTextColor(red);
    display->setCursor(1, 22);
    display->print("SYSTEM OK");
}

void resetMatrixRain()
{
    for (int column = 0; column < PANEL_WIDTH / 4; column++)
    {
        matrixRainY[column] = random(-PANEL_HEIGHT, 0);
    }
}

void drawMatrixRain()
{
    static unsigned long lastMatrixRainFrame = 0;

    if (millis() - lastMatrixRainFrame < 75)
    {
        return;
    }

    lastMatrixRainFrame = millis();

    uint16_t headColour = display->color565(180, 255, 180);
    uint16_t brightGreen = display->color565(0, 255, 40);
    uint16_t dimGreen = display->color565(0, 80, 10);

    display->clearScreen();
    display->setTextWrap(false);
    display->setTextSize(1);

    for (int column = 0; column < PANEL_WIDTH / 4; column++)
    {
        int x = column * 4;
        int headY = matrixRainY[column];

        for (int tail = 0; tail < 5; tail++)
        {
            int y = headY - tail * 6;

            if (y >= -5 && y < PANEL_HEIGHT)
            {
                display->setCursor(x, y);

                if (tail == 0)
                {
                    display->setTextColor(headColour);
                }
                else if (tail < 3)
                {
                    display->setTextColor(brightGreen);
                }
                else
                {
                    display->setTextColor(dimGreen);
                }

                display->print(random(0, 2));
            }
        }

        matrixRainY[column] += random(1, 3);

        if (matrixRainY[column] > PANEL_HEIGHT + 24)
        {
            matrixRainY[column] = random(-PANEL_HEIGHT, 0);
        }
    }
}

void drawPoop()
{
    if (millis() - lastPoopFrame < 120)
    {
        return;
    }

    lastPoopFrame = millis();

    uint16_t brown = display->color565(120, 55, 15);
    uint16_t darkBrown = display->color565(55, 22, 5);
    uint16_t highlight = display->color565(210, 125, 45);
    uint16_t white = display->color565(255, 255, 255);
    uint16_t black = display->color565(0, 0, 0);
    uint16_t pink = display->color565(255, 85, 150);

    int bounce = (millis() / 400) % 2;
    int x = 16;
    int y = 3 + bounce;

    display->clearScreen();

    display->fillRoundRect(x + 18, y, 12, 6, 2, brown);
    display->fillRoundRect(x + 13, y + 5, 22, 7, 3, brown);
    display->fillRoundRect(x + 8, y + 11, 32, 8, 4, brown);
    display->fillRoundRect(x + 3, y + 18, 42, 10, 4, brown);

    display->drawFastHLine(x + 10, y + 18, 29, darkBrown);
    display->drawFastHLine(x + 7, y + 27, 35, darkBrown);
    display->drawPixel(x + 25, y + 2, highlight);
    display->drawPixel(x + 29, y + 7, highlight);
    display->drawPixel(x + 35, y + 15, highlight);

    display->fillCircle(x + 16, y + 19, 3, white);
    display->fillCircle(x + 31, y + 19, 3, white);
    display->fillCircle(x + 17, y + 20, 1, black);
    display->fillCircle(x + 30, y + 20, 1, black);

    display->drawPixel(x + 22, y + 24, pink);
    display->drawPixel(x + 23, y + 25, pink);
    display->drawPixel(x + 24, y + 24, pink);

    for (int sparkle = 0; sparkle < 4; sparkle++)
    {
        uint16_t sparkleColour = random(0, 2) == 0 ? highlight : white;
        display->drawPixel(random(2, PANEL_WIDTH - 2), random(2, PANEL_HEIGHT - 2), sparkleColour);
    }
}

void setup()
{
    Serial.begin(115200);

    randomSeed(esp_random());

    setupDisplay();
    connectToWiFi();
    setupInternetTime();
    setupNetworkWorker();
    setupWebServer();
}

void loop()
{
    delay(1); // Yield between frames and keep background tasks responsive.
    maintainWiFi();
    applyNetworkResults();
    server.handleClient();

    if (displayMode == DISPLAY_HALLOWEEN)
    {
        drawHalloween();
        return;
    }

    if (displayMode == DISPLAY_ARRIVALS)
    {
        updateArrivalText();
        drawArrivals();
        return;
    }

    if (displayMode == DISPLAY_HACKED)
    {
        drawHacked();
        return;
    }

    if (displayMode == DISPLAY_MATRIX_RAIN)
    {
        drawMatrixRain();
        return;
    }

    if (displayMode == DISPLAY_POOP)
    {
        drawPoop();
        return;
    }

    if (displayMode == DISPLAY_BASEBALL)
    {
        if (homerunAnimationActive)
        {
            drawHomeRunAnimation();
            return;
        }

        drawBaseballScoreboard();
        return;
    }

    if (displayMode == DISPLAY_FULL_SCROLL)
    {
        drawFullScreenScroll();
        return;
    }

    if (showClockWeatherIcon)
    {
        updateWeatherText();
    }

    if (messageMode == MESSAGE_WEATHER)
    {
        updateWeatherText();
    }
    else if (messageMode == MESSAGE_TRAMS)
    {
        updateTramText();
    }

    drawClock();
}
