// =====================================================================
// WI-FI SETTINGS
// =====================================================================
//
// Wi-Fi allows the ESP32 to communicate with your router and,
// through the router, with the Internet.
//
// SSID means:
//
//     Service Set Identifier
//
// It is simply the technical name for the name of a Wi-Fi network.
//
// Replace the text below with your own Wi-Fi network name
// and password.
//

const char *WIFI_NAME = "YOUR_WIFI_NAME";
const char *WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";

// =====================================================================
// CONNECT TO WI-FI
// =====================================================================
//
// This function:
//
//     1. Starts a Wi-Fi connection.
//     2. Waits until the ESP32 has successfully joined the network.
//     3. Prints useful information in the Serial Monitor.
//
// This function only needs to run once during setup().
//

void connectToWiFi()
{

    Serial.println();
    Serial.print("Connecting to Wi-Fi network: ");
    Serial.println(WIFI_NAME);

    // WiFi.begin() tells the ESP32 which wireless network
    // it should try to join.

    WiFi.begin(
        WIFI_NAME,
        WIFI_PASSWORD);

    // WL_CONNECTED means:
    //
    //     Wireless Local Area Network connected.
    //
    // Until that happens, stay inside this loop and keep checking.

    while (WiFi.status() != WL_CONNECTED)
    {

        delay(500);

        Serial.print(".");
    }

    // If we have reached this point, the connection worked.

    Serial.println();
    Serial.println("Wi-Fi connected!");

    // Every device on your home network gets an Internet Protocol
    // address, usually something similar to:
    //
    //     192.168.1.42
    //
    // WiFi.localIP() tells us the address given to this ESP32.

    Serial.print("ESP32 Internet Protocol address: ");
    Serial.println(WiFi.localIP());

    // This shows how strong the Wi-Fi signal is.
    //
    // RSSI means:
    //
    //     Received Signal Strength Indicator
    //
    // It is measured in decibels relative to one milliwatt.
    //
    // Rough guide:
    //
    //     -30 = extremely strong
    //     -50 = very good
    //     -70 = usable
    //     -85 = weak

    Serial.print("Wi-Fi signal strength: ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm");
}

void setup()
{

    Serial.begin(115200);

    // Your existing display setup goes here...

    connectToWiFi();
}