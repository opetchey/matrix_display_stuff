/*
  =====================================================================
  LEARNING SKETCH
  ESP32-S3 + 64 x 32 HUB75 RED-GREEN-BLUE LED MATRIX
  =====================================================================

  PURPOSE
  -------

  This sketch is designed as a simple base project for learning.

  It contains clearly separated sections for:

      1. Libraries
      2. Hardware settings
      3. Program settings
      4. Global variables
      5. User-defined display functions
      6. Arduino setup()
      7. Arduino loop()

  The central idea is:

      setup() runs ONCE when the ESP32 starts.

      loop() runs AGAIN AND AGAIN forever.

  The display effect is chosen manually by changing which function
  is called inside loop().

  ---------------------------------------------------------------------
  HARDWARE
  ---------------------------------------------------------------------

  ESP32-S3 microcontroller board

  64 x 32 HUB75 RGB LED matrix panel

  RGB means:

      Red
      Green
      Blue

  LED means:

      Light-Emitting Diode

  HUB75 is the commonly used 16-pin signal interface found on many
  RGB LED matrix panels.

  ---------------------------------------------------------------------
  LIBRARIES REQUIRED
  ---------------------------------------------------------------------

  Install these using the Arduino Library Manager:

      ESP32 HUB75 LED MATRIX PANEL DMA Display
      by MrCodetastic

      Adafruit GFX Library

      FastLED

  DMA means:

      Direct Memory Access

  Direct Memory Access allows hardware inside the ESP32 to move large
  amounts of display data efficiently, without the main program having
  to manually switch every signal pin on and off.

  GFX is short for:

      Graphics

  ---------------------------------------------------------------------
  PLASMA EFFECT ATTRIBUTION
  ---------------------------------------------------------------------

  The plasma effect is adapted from an example in the
  ESP32-HUB75-MatrixPanel-DMA library by MrCodetastic.

  Portions of that example were adapted from:

      Aurora by Jason Coon

  and:

      LedEffects Plasma by Robert Atkins

  The example uses the MIT licence.

  If substantial parts of that code are redistributed, the original
  copyright and licence notice should also be retained.
*/

// =====================================================================
// SECTION 1
// LIBRARIES
// =====================================================================
//
// #include means:
//
//     "Make code from this library available to this program."
//
// The first library controls the HUB75 matrix.
//
// FastLED provides useful colour tools and fast mathematical functions
// for animations.
//

#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <FastLED.h>

// =====================================================================
// SECTION 2
// PANEL SETTINGS
// =====================================================================
//
// #define creates a name that the compiler replaces with a value
// before the program is compiled.
//
// For example:
//
//     PANEL_WIDTH
//
// will be replaced by:
//
//     64
//
// wherever it appears later in the program.
//

#define PANEL_WIDTH 64
#define PANEL_HEIGHT 32
#define PANEL_CHAIN 1

// =====================================================================
// SECTION 3
// ESP32-S3 TO HUB75 PIN CONNECTIONS
// =====================================================================
//
// GPIO means:
//
//     General-Purpose Input/Output
//
// A General-Purpose Input/Output pin is a programmable electrical pin
// on the ESP32.
//
// In this project, the pins are being used as OUTPUTS that send signals
// from the ESP32 to the matrix.
//
// These are the pin numbers that already work with this panel.
//
// Once the wiring works, this section should normally be left alone
// while experimenting with graphics.
//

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

// This 64 x 32 panel does not need address line E.
//
// -1 means:
//
//     "Do not use a physical ESP32 pin for this signal."
//
#define E_PIN -1

#define LAT_PIN 10
#define OE_PIN 11
#define CLK_PIN 9

// =====================================================================
// SECTION 4
// PROGRAM SETTINGS
// =====================================================================

// ---------------------------------------------------------------------
// CLOCK STARTING TIME
// ---------------------------------------------------------------------
//
// This sketch does NOT use Wi-Fi, Bluetooth, or the Internet.
//
// Therefore, the ESP32 does not automatically know the real time.
//
// We manually tell it what time to start from.
//
// Example:
//
//     14:37:00
//
// means:
//
//     14 hours
//     37 minutes
//     0 seconds
//

const int CLOCK_START_HOUR = 14;
const int CLOCK_START_MINUTE = 37;
const int CLOCK_START_SECOND = 0;

// ---------------------------------------------------------------------
// WHAT DOES const MEAN?
// ---------------------------------------------------------------------
//
// const means:
//
//     "This value should not change while the program is running."
//
// So:
//
//     const int DISPLAY_BRIGHTNESS = 80;
//
// creates an integer called DISPLAY_BRIGHTNESS whose value stays 80.
//

const int DISPLAY_BRIGHTNESS = 80;

// =====================================================================
// SECTION 5
// GLOBAL VARIABLES
// =====================================================================
//
// A global variable is a variable created outside all functions.
//
// That means different functions can use it.
//
// These variables exist for the whole time the program is running.
//

// ---------------------------------------------------------------------
// DISPLAY OBJECT
// ---------------------------------------------------------------------
//
// This variable represents the LED matrix.
//
// MatrixPanel_I2S_DMA is a type created by the HUB75 library.
//
// I2S stands for:
//
//     Inter-IC Sound
//
// I2S was originally designed for moving digital audio data.
//
// The HUB75 library repurposes ESP32 hardware related to I2S so that
// data can be sent very quickly to the LED matrix.
//
// The * symbol means that display is a POINTER.
//
// A pointer stores the location of another object in memory.
//
// You do not need to understand pointers deeply yet.
//
// For now, think of:
//
//     display
//
// as:
//
//     "the thing that gives us access to the LED matrix."
//

MatrixPanel_I2S_DMA *display = nullptr;

// ---------------------------------------------------------------------
// WHAT DOES nullptr MEAN?
// ---------------------------------------------------------------------
//
// nullptr means:
//
//     "This pointer does not currently point to anything."
//
// Later, inside setup(), we create the actual display object and make
// this pointer refer to it.
//

// ---------------------------------------------------------------------
// PLASMA VARIABLES
// ---------------------------------------------------------------------
//
// uint16_t means:
//
//     unsigned 16-bit integer
//
// unsigned means:
//
//     it cannot store negative numbers.
//
// 16-bit means:
//
//     it can store values from 0 to 65,535.
//
// plasmaTime changes a little every frame.
//
// The plasma maths uses it to make the pattern move.
//

uint16_t plasmaTime = 0;

// ---------------------------------------------------------------------
// CRGB COLOUR VARIABLE
// ---------------------------------------------------------------------
//
// CRGB is a colour type provided by FastLED.
//
// It stores:
//
//     Red
//     Green
//     Blue
//
// values together in one object.
//

CRGB plasmaColour;

// ---------------------------------------------------------------------
// COLOUR PALETTE
// ---------------------------------------------------------------------
//
// CRGBPalette16 is another FastLED type.
//
// A palette is a collection of colours.
//
// The plasma calculation produces a number.
//
// That number is then used to choose a colour from this palette.
//
// Try replacing:
//
//     RainbowColors_p
//
// with:
//
//     HeatColors_p
//     LavaColors_p
//     CloudColors_p
//     PartyColors_p
//     RainbowStripeColors_p
//

CRGBPalette16 plasmaPalette = RainbowColors_p;

// =====================================================================
// SECTION 6
// USER-DEFINED DISPLAY FUNCTIONS
// =====================================================================
//
// These are functions WE create.
//
// Arduino does NOT automatically run them.
//
// They run only when something else calls them.
//
// This is the main section to experiment with.
//
// A useful design rule is:
//
//     ONE DISPLAY EFFECT = ONE FUNCTION
//
// Examples you might add later:
//
//     drawStars()
//     drawSnake()
//     drawText()
//     drawGameOfLife()
//     drawFire()
//     drawPacman()
//     drawWeather()
//

// =====================================================================
// DISPLAY FUNCTION 1
// SOLID COLOUR
// =====================================================================
//
// void means:
//
//     "This function does not return a value."
//
// The function receives three values:
//
//     red
//     green
//     blue
//
// Each value is a uint8_t.
//
// uint8_t means:
//
//     unsigned 8-bit integer
//
// It can store values from:
//
//     0 to 255
//
// This is convenient for colour values because:
//
//       0 = none of that colour
//     255 = maximum amount of that colour
//
// Examples:
//
//     drawSolidColour(255, 0, 0);
//     Red
//
//     drawSolidColour(0, 255, 0);
//     Green
//
//     drawSolidColour(0, 0, 255);
//     Blue
//
//     drawSolidColour(255, 255, 0);
//     Yellow
//
//     drawSolidColour(255, 0, 255);
//     Magenta
//
//     drawSolidColour(0, 255, 255);
//     Cyan
//
//     drawSolidColour(255, 255, 255);
//     White
//
//     drawSolidColour(0, 0, 0);
//     Black / display off
//

void drawSolidColour(uint8_t red, uint8_t green, uint8_t blue)
{

    // The -> symbol means:
    //
    //     "Use a function belonging to the object that display points to."
    //
    // fillScreenRGB888() fills the entire display with one colour.

    display->fillScreenRGB888(
        red,
        green,
        blue);
}

// =====================================================================
// DISPLAY FUNCTION 2
// SIMPLE CLOCK
// =====================================================================
//
// This clock is deliberately simple.
//
// It does not use:
//
//     Wi-Fi
//     Network Time Protocol
//     Bluetooth
//     Internet time
//
// Instead:
//
//     1. We manually set a starting time.
//
//     2. millis() tells us how many milliseconds have passed since
//        the ESP32 started.
//
//     3. We add that elapsed time to the starting time.
//
// millis() is provided by Arduino automatically.
//
// One second = 1,000 milliseconds.
//

void drawClock()
{

    // ---------------------------------------------------------------
    // HOW LONG HAS THE ESP32 BEEN RUNNING?
    // ---------------------------------------------------------------
    //
    // unsigned long is an integer type suitable for large positive
    // numbers.
    //
    // millis() returns elapsed milliseconds.
    //
    // Dividing by 1000 converts milliseconds into whole seconds.
    //

    unsigned long secondsSinceStart =
        millis() / 1000;

    // ---------------------------------------------------------------
    // CONVERT THE MANUAL STARTING TIME TO SECONDS
    // ---------------------------------------------------------------
    //
    // One hour:
    //
    //     60 minutes x 60 seconds
    //     = 3600 seconds
    //
    // One minute:
    //
    //     60 seconds
    //
    // The UL after 3600 and 60 means:
    //
    //     unsigned long
    //
    // It helps the compiler treat the maths as a large positive integer.
    //

    unsigned long startingTimeInSeconds =
        CLOCK_START_HOUR * 3600UL + CLOCK_START_MINUTE * 60UL + CLOCK_START_SECOND;

    // ---------------------------------------------------------------
    // ADD ELAPSED TIME
    // ---------------------------------------------------------------

    unsigned long currentTimeInSeconds =
        startingTimeInSeconds + secondsSinceStart;

    // ---------------------------------------------------------------
    // KEEP THE TIME INSIDE ONE DAY
    // ---------------------------------------------------------------
    //
    // One day contains:
    //
    //     24 x 60 x 60
    //     = 86,400 seconds
    //
    // % is called the MODULO operator.
    //
    // It returns the remainder after division.
    //
    // This makes the time return to 00:00 after 23:59.
    //

    currentTimeInSeconds =
        currentTimeInSeconds % 86400UL;

    // ---------------------------------------------------------------
    // EXTRACT HOURS
    // ---------------------------------------------------------------

    int hours =
        currentTimeInSeconds / 3600;

    // ---------------------------------------------------------------
    // EXTRACT MINUTES
    // ---------------------------------------------------------------

    int minutes =
        (currentTimeInSeconds % 3600) / 60;

    // ---------------------------------------------------------------
    // EXTRACT SECONDS
    // ---------------------------------------------------------------

    int seconds =
        currentTimeInSeconds % 60;

    // ---------------------------------------------------------------
    // CLEAR THE PREVIOUS FRAME
    // ---------------------------------------------------------------

    display->clearScreen();

    // ---------------------------------------------------------------
    // CREATE THE CLOCK TEXT
    // ---------------------------------------------------------------
    //
    // char means:
    //
    //     character
    //
    // char clockText[6] creates space for characters such as:
    //
    //     1 4 : 3 7
    //
    // plus one hidden ending character used by C-style text strings.
    //

    char clockText[6];

    // sprintf means:
    //
    //     string print formatted
    //
    // It builds formatted text.
    //
    // %02d means:
    //
    //     display an integer using at least two digits
    //
    // So:
    //
    //     7 becomes 07
    //

    sprintf(
        clockText,
        "%02d:%02d",
        hours,
        minutes);

    // ---------------------------------------------------------------
    // DRAW THE TEXT
    // ---------------------------------------------------------------

    display->setTextWrap(false);

    // Text size 2 means:
    //
    //     draw the default font at twice its normal size.

    display->setTextSize(2);

    // color565() converts Red-Green-Blue values into the colour format
    // used internally by many graphics functions.

    display->setTextColor(
        display->color565(
            0,
            180,
            255));

    // setCursor(x, y)
    //
    // tells the graphics library where text should begin.
    //
    // x = horizontal position
    // y = vertical position

    display->setCursor(
        2,
        5);

    // print() draws the text.

    display->print(clockText);

    // ---------------------------------------------------------------
    // DRAW THE SECONDS BAR
    // ---------------------------------------------------------------
    //
    // map() converts one numerical range into another.
    //
    // Here:
    //
    //     0 to 59 seconds
    //
    // becomes:
    //
    //     1 to 64 pixels
    //

    int secondsBarWidth =
        map(
            seconds,
            0,
            59,
            1,
            PANEL_WIDTH);

    // Draw a dark track across the bottom.

    display->fillRect(
        0,
        28,
        PANEL_WIDTH,
        4,
        display->color565(
            10,
            10,
            10));

    // Draw the bright part of the seconds bar.

    display->fillRect(
        0,
        28,
        secondsBarWidth,
        4,
        display->color565(
            255,
            40,
            140));
}

// =====================================================================
// DISPLAY FUNCTION 3
// PLASMA FIELD
// =====================================================================
//
// This section is adapted from the MrCodetastic HUB75 example.
//
// This demonstrates an important programming skill:
//
//     TAKE THE INTERESTING PART OF AN EXAMPLE
//
// rather than copying the whole program.
//
// We are NOT using MrCodetastic's:
//
//     panel dimensions
//     pin definitions
//     setup()
//     loop()
//
// because our project already has working versions of those.
//
// We are borrowing the actual animation idea and adapting it into:
//
//     drawPlasma()
//
// FastLED provides several useful functions:
//
//     sin8()
//     sin16()
//     cos8()
//     ColorFromPalette()
//
// sin means:
//
//     sine
//
// cos means:
//
//     cosine
//
// These are wave functions.
//
// Combining several waves produces smooth organic-looking patterns.
//

void drawPlasma()
{

    // ---------------------------------------------------------------
    // VISIT EVERY PIXEL ON THE PANEL
    // ---------------------------------------------------------------
    //
    // A for loop repeats something while changing a variable.
    //
    // This one makes x go from:
    //
    //     0 to 63
    //
    // because our panel is 64 pixels wide.
    //

    for (int x = 0; x < PANEL_WIDTH; x++)
    {

        // This second loop makes y go from:
        //
        //     0 to 31
        //
        // because our panel is 32 pixels high.

        for (int y = 0; y < PANEL_HEIGHT; y++)
        {

            // -----------------------------------------------------------
            // CALCULATE A VALUE FOR THIS PIXEL
            // -----------------------------------------------------------
            //
            // int16_t means:
            //
            //     signed 16-bit integer
            //
            // signed means it CAN contain negative numbers.
            //
            // 16-bit means it can represent approximately:
            //
            //     -32,768 to +32,767
            //

            int16_t value = 128;

            // sin8() gives us a smoothly changing wave value.
            //
            // wibble is simply a friendly variable name chosen by the
            // original example.

            uint8_t wibble =
                sin8(plasmaTime);

            // Add several different waves together.

            value +=
                sin16(
                    x * wibble * 3 + plasmaTime);

            value +=
                cos16(
                    y * (128 - wibble) + plasmaTime);

            value +=
                sin16(
                    y * x * cos8(-plasmaTime) / 8);

            // -----------------------------------------------------------
            // TURN THE NUMBER INTO A COLOUR
            // -----------------------------------------------------------
            //
            // >> means:
            //
            //     bit shift right
            //
            // value >> 8 roughly turns a larger 16-bit number into a
            // smaller 8-bit number.
            //
            // That smaller number is used to choose a colour from the
            // palette.
            //

            plasmaColour =
                ColorFromPalette(
                    plasmaPalette,
                    value >> 8);

            // -----------------------------------------------------------
            // DRAW THE PIXEL
            // -----------------------------------------------------------

            display->drawPixelRGB888(
                x,
                y,
                plasmaColour.r,
                plasmaColour.g,
                plasmaColour.b);
        }
    }

    // ---------------------------------------------------------------
    // ADVANCE THE ANIMATION
    // ---------------------------------------------------------------
    //
    // ++ means:
    //
    //     add 1
    //
    // So:
    //
    //     plasmaTime++;
    //
    // means:
    //
    //     plasmaTime = plasmaTime + 1;
    //
    // Next time drawPlasma() runs, the maths produces a slightly
    // different picture.
    //

    plasmaTime++;
}

// =====================================================================
// SECTION 7
// ARDUINO setup() FUNCTION
// =====================================================================
//
// Arduino automatically calls setup() ONCE.
//
// It runs when:
//
//     the ESP32 receives power
//     the ESP32 is reset
//     a new sketch finishes uploading
//
// setup() is used to prepare everything before the main program begins.
//

void setup()
{

    // ---------------------------------------------------------------
    // START SERIAL COMMUNICATION
    // ---------------------------------------------------------------
    //
    // Serial means communication between the ESP32 and the computer.
    //
    // 115200 is the baud rate.
    //
    // Baud rate means roughly:
    //
    //     how quickly serial data is transmitted.
    //

    Serial.begin(115200);

    Serial.println();
    Serial.println("==============================");
    Serial.println("64x32 MATRIX LEARNING SKETCH");
    Serial.println("==============================");

    // ---------------------------------------------------------------
    // DEFINE THE PHYSICAL PIN CONNECTIONS
    // ---------------------------------------------------------------
    //
    // HUB75_I2S_CFG is a configuration type provided by the
    // HUB75 matrix library.
    //
    // i2s_pins stores the list of General-Purpose Input/Output
    // pin numbers used for the display.
    //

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

    // ---------------------------------------------------------------
    // CREATE DISPLAY CONFIGURATION
    // ---------------------------------------------------------------

    HUB75_I2S_CFG mxconfig(
        PANEL_WIDTH,
        PANEL_HEIGHT,
        PANEL_CHAIN,
        pins);

    // ---------------------------------------------------------------
    // CREATE THE DISPLAY OBJECT
    // ---------------------------------------------------------------
    //
    // new creates an object in memory.
    //
    // The pointer called display is then made to point to that object.
    //

    display =
        new MatrixPanel_I2S_DMA(
            mxconfig);

    // ---------------------------------------------------------------
    // SET DISPLAY BRIGHTNESS
    // ---------------------------------------------------------------

    display->setBrightness8(
        DISPLAY_BRIGHTNESS);

    // ---------------------------------------------------------------
    // START THE DISPLAY HARDWARE
    // ---------------------------------------------------------------
    //
    // begin() returns true if startup succeeded.
    //
    // ! means:
    //
    //     NOT
    //
    // Therefore:
    //
    //     if (!display->begin())
    //
    // means:
    //
    //     "If display startup did NOT succeed..."
    //

    if (!display->begin())
    {

        Serial.println(
            "ERROR: Display failed to start!");

        // while (true) means:
        //
        //     repeat forever
        //
        // We deliberately stop here if display initialization failed.

        while (true)
        {
            delay(1000);
        }
    }

    // Start with a black screen.

    display->clearScreen();

    Serial.println("Display ready!");
}

// =====================================================================
// SECTION 8
// ARDUINO loop() FUNCTION
// =====================================================================
//
// Arduino automatically calls loop() repeatedly.
//
// When loop() reaches its closing:
//
//     }
//
// Arduino immediately starts loop() again.
//
// This is where we manually choose which display function is active.
//
// IMPORTANT:
//
// Leave only ONE display function uncommented at a time.
//
// A line beginning with:
//
//     //
//
// is a comment and is ignored by the compiler.
//

void loop()
{

    // =================================================================
    // CHOICE 1
    // SOLID COLOUR
    // =================================================================
    //
    // Remove the // at the start of the line to activate it.
    //
    // Try:
    //
    //     255, 0, 0       Red
    //     0, 255, 0       Green
    //     0, 0, 255       Blue
    //     255, 255, 0     Yellow
    //

    drawSolidColour(255, 0, 0);

    // =================================================================
    // CHOICE 2
    // SIMPLE CLOCK
    // =================================================================

    // drawClock();

    // =================================================================
    // CHOICE 3
    // PLASMA FIELD
    // =================================================================
    //
    // This is currently active.
    //

    // drawPlasma();

    // =================================================================
    // WHAT HAPPENS NEXT?
    // =================================================================
    //
    // Arduino now reaches the bottom of loop().
    //
    // It immediately starts again from the top.
    //
    // Therefore:
    //
    //     drawSolidColour()
    //
    // keeps drawing the same colour.
    //
    //     drawClock()
    //
    // repeatedly recalculates the time and redraws the clock.
    //
    //     drawPlasma()
    //
    // repeatedly calculates the next animation frame.
    //
    // =================================================================
}