// =====================================================================
// LIBRARIES
// =====================================================================

#include <WebServer.h>

// =====================================================================
// WEB SERVER
// =====================================================================
//
// Port 80 is the normal port used by ordinary web pages.
//

WebServer server(80);

// =====================================================================
// DISPLAY MODES
// =====================================================================
//
// enum means "enumeration".
// It lets us give readable names to a set of choices.
//

enum DisplayMode
{
    MODE_CLOCK,
    MODE_PLASMA,
    MODE_RED,
    MODE_GREEN,
    MODE_BLUE,
    MODE_OFF
};

// Start in clock mode.
DisplayMode currentMode = MODE_CLOCK;

// =====================================================================
// WEB PAGE
// =====================================================================
//
// This is ordinary Hypertext Markup Language, or HTML.
//
// The ESP32 stores this text and sends it to the browser.
//

const char WEB_PAGE[] = R"rawliteral(

<!DOCTYPE html>

<html>

<head>

  <meta name="viewport"
        content="width=device-width, initial-scale=1">

  <title>Matrix Controller</title>

  <style>

    body {
      font-family: -apple-system, BlinkMacSystemFont, sans-serif;
      background: #111;
      color: white;
      text-align: center;
      padding: 24px;
    }

    h1 {
      margin-bottom: 8px;
    }

    p {
      color: #aaa;
      margin-bottom: 24px;
    }

    button {
      width: 90%;
      max-width: 340px;
      padding: 18px;
      margin: 8px;
      border: none;
      border-radius: 16px;
      font-size: 20px;
      font-weight: bold;
      color: white;
    }

    .clock {
      background: #246bfe;
    }

    .plasma {
      background: #8b3dff;
    }

    .red {
      background: #d62828;
    }

    .green {
      background: #159947;
    }

    .blue {
      background: #1769ff;
    }

    .off {
      background: #444;
    }

  </style>

</head>

<body>

  <h1>LED Matrix</h1>

  <p>Choose what the display should show</p>


  <button class="clock"
          onclick="sendCommand('/clock')">
    CLOCK
  </button>


  <button class="plasma"
          onclick="sendCommand('/plasma')">
    PLASMA
  </button>


  <button class="red"
          onclick="sendCommand('/red')">
    RED
  </button>


  <button class="green"
          onclick="sendCommand('/green')">
    GREEN
  </button>


  <button class="blue"
          onclick="sendCommand('/blue')">
    BLUE
  </button>


  <button class="off"
          onclick="sendCommand('/off')">
    OFF
  </button>


  <script>

    function sendCommand(command) {
      fetch(command);
    }

  </script>

</body>

</html>

)rawliteral";

// =====================================================================
// SECTION 7
// WEB PAGE HANDLER
// =====================================================================
//
// When the browser asks for:
//
//     /
//
// send the main web page.
//

void handleHomePage()
{

    server.send(
        200,
        "text/html",
        WEB_PAGE);
}

// =====================================================================
// BUTTON HANDLERS
// =====================================================================
//
// Each of these functions changes currentMode.
// They do not directly draw the display.
// loop() will notice the new mode and call the correct display function.
//

// CLOCK
void handleClock()
{

    currentMode = MODE_CLOCK;

    Serial.println("Display mode: CLOCK");

    server.send(
        200,
        "text/plain",
        "CLOCK");
}

// PLASMA

void handlePlasma()
{

    currentMode = MODE_PLASMA;

    Serial.println("Display mode: PLASMA");

    server.send(
        200,
        "text/plain",
        "PLASMA");
}

// RED

void handleRed()
{

    currentMode = MODE_RED;

    Serial.println("Display mode: RED");

    server.send(
        200,
        "text/plain",
        "RED");
}

// GREEN

void handleGreen()
{

    currentMode = MODE_GREEN;

    Serial.println("Display mode: GREEN");

    server.send(
        200,
        "text/plain",
        "GREEN");
}

// BLUE

void handleBlue()
{

    currentMode = MODE_BLUE;

    Serial.println("Display mode: BLUE");

    server.send(
        200,
        "text/plain",
        "BLUE");
}

// OFF

void handleOff()
{

    currentMode = MODE_OFF;

    Serial.println("Display mode: OFF");

    server.send(
        200,
        "text/plain",
        "OFF");
}

// =====================================================================
// SET UP THE WEB SERVER
// =====================================================================
//
// server.on() means:
//
//     "When somebody asks for this web address,
//      call this function."
//

void setupWebServer()
{

    server.on(
        "/",
        handleHomePage);

    server.on(
        "/clock",
        handleClock);

    server.on(
        "/plasma",
        handlePlasma);

    server.on(
        "/red",
        handleRed);

    server.on(
        "/green",
        handleGreen);

    server.on(
        "/blue",
        handleBlue);

    server.on(
        "/off",
        handleOff);

    // Start listening for web requests.

    server.begin();

    Serial.println("Web server started.");
}

// =====================================================================
// SETUP
// =====================================================================
//
// Add this material to your existing setup().
//
// Your existing display initialization should still happen before or
// around this section.
//

void setup()
{

    Serial.begin(115200);

    // ---------------------------------------------------------------
    // YOUR EXISTING DISPLAY INITIALIZATION GOES HERE
    // ---------------------------------------------------------------
    //
    // For example:
    //
    // setupDisplay();
    //
    // or your existing HUB75 initialization code.
    //

    // Connect to Wi-Fi.

    connectToWiFi();

    // If you use drawInternetClock(), also set up Internet time here.
    //
    // Example:
    //
    // configTzTime(
    //   "CET-1CEST,M3.5.0,M10.5.0/3",
    //   "pool.ntp.org",
    //   "time.google.com"
    // );

    // Start the web server.

    setupWebServer();
}

// =====================================================================
// SECTION 11
// LOOP
// =====================================================================

void loop()
{

    // ---------------------------------------------------------------
    // CHECK FOR WEB REQUESTS
    // ---------------------------------------------------------------
    //
    // This should happen frequently.
    //
    // If the iPhone has pressed a button, handleClient() notices the
    // request and calls the corresponding handler function.
    //

    server.handleClient();

    // ---------------------------------------------------------------
    // DRAW THE CURRENT DISPLAY MODE
    // ---------------------------------------------------------------

    if (currentMode == MODE_CLOCK)
    {

        drawInternetClock();
    }

    else if (currentMode == MODE_PLASMA)
    {

        drawPlasma();
    }

    else if (currentMode == MODE_RED)
    {

        drawSolidColour(
            255,
            0,
            0);
    }

    else if (currentMode == MODE_GREEN)
    {

        drawSolidColour(
            0,
            255,
            0);
    }

    else if (currentMode == MODE_BLUE)
    {

        drawSolidColour(
            0,
            0,
            255);
    }

    else if (currentMode == MODE_OFF)
    {

        drawSolidColour(
            0,
            0,
            0);
    }
}