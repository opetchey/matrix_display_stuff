#include <time.h>

// =====================================================================
// SET UP INTERNET TIME
// =====================================================================
//
// NTP means:
//
//     Network Time Protocol
//
// It lets computers obtain accurate time from time servers
// on the Internet.
//
// The timezone string below describes Central European Time
// and Central European Summer Time, including the daylight-saving
// change used in Switzerland.
//

void setupInternetTime()
{

    configTzTime(
        "CET-1CEST,M3.5.0,M10.5.0/3",
        "pool.ntp.org",
        "time.google.com");

    Serial.print("Waiting for Internet time");

    struct tm timeInformation;

    while (!getLocalTime(&timeInformation))
    {

        Serial.print(".");

        delay(500);
    }

    Serial.println();
    Serial.println("Time synchronized!");
}

void setup()
{

    Serial.begin(115200);

    connectToWiFi();

    setupInternetTime();
}

void drawInternetClock()
{

    // ---------------------------------------------------------------
    // ASK THE ESP32 FOR THE CURRENT LOCAL TIME
    // ---------------------------------------------------------------

    struct tm now;

    // getLocalTime() fills "now" with the current time.
    // If it fails, simply leave the display unchanged.

    if (!getLocalTime(&now))
    {
        Serial.println("Could not get the current time.");
        return;
    }

    // ---------------------------------------------------------------
    // EXTRACT HOURS, MINUTES AND SECONDS
    // ---------------------------------------------------------------

    int hours = now.tm_hour;
    int minutes = now.tm_min;
    int seconds = now.tm_sec;

    // ---------------------------------------------------------------
    // CLEAR THE OLD FRAME
    // ---------------------------------------------------------------

    display->clearScreen();

    // ---------------------------------------------------------------
    // CREATE TEXT SUCH AS:
    //
    //     17:42
    //
    // char means "character".
    //
    // We need 6 spaces:
    //
    //     5 visible characters
    //     plus the hidden string-ending character.
    // ---------------------------------------------------------------

    char timeText[6];

    sprintf(
        timeText,
        "%02d:%02d",
        hours,
        minutes);

    // ---------------------------------------------------------------
    // DRAW THE TIME
    // ---------------------------------------------------------------

    display->setTextWrap(false);

    display->setTextSize(2);

    // Cyan-blue text.
    display->setTextColor(
        display->color565(
            0,
            180,
            255));

    display->setCursor(
        2,
        5);

    display->print(timeText);

    // ---------------------------------------------------------------
    // DRAW THE SECONDS BAR
    // ---------------------------------------------------------------
    //
    // map() converts:
    //
    //     0 to 59 seconds
    //
    // into:
    //
    //     1 to 64 pixels
    // ---------------------------------------------------------------

    int barWidth =
        map(
            seconds,
            0,
            59,
            1,
            PANEL_WIDTH);

    // Dark background track.

    display->fillRect(
        0,           // x position
        28,          // y position
        PANEL_WIDTH, // width
        4,           // height
        display->color565(
            10,
            10,
            15));

    // Bright seconds bar.

    display->fillRect(
        0,
        28,
        barWidth,
        4,
        display->color565(
            255,
            40,
            140));
}