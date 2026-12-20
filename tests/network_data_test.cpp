#include "../internet_clock/network_data.h"
#include <cassert>
#include <iostream>
#include <string>

int main()
{
    NetworkResult weather = {};
    const char *forecast = R"json({
      "current": {"weather_code": 73},
      "daily": {
        "precipitation_sum": [1.5], "temperature_2m_min": [-2.7],
        "temperature_2m_max": [-1.0], "weather_code": [3]
      }
    })json";
    assert(parseWeather(forecast, weather));
    assert(weather.weatherCode == 73 && weather.dailyWeatherCode == 3);
    assert(weather.highTemperature == -1 && weather.lowTemperature == -3);
    assert(weather.rain == 1.5f);
    assert(!parseWeather("{broken", weather));
    assert(!parseWeather("{}", weather));
    assert(!parseWeather(R"({"daily":{"weather_code":[0],"temperature_2m_max":[null],"temperature_2m_min":[0],"precipitation_sum":[0]}})", weather));

    // Reordered fields, whitespace, escaped quotes and decoded Unicode.
    const char *board = R"json({"stationboard": [
      {"number": "11", "category": "T", "to": "Z\u00fcrich, Bucheggplatz",
       "stop": {"delay": 3, "arrival": "2026-10-31T23:59:00+01:00"}},
      {"to": "Zürich, Bahnhof \"Nord\"", "number": "32", "category": "BUS",
       "stop": {"arrival": null, "departure": "2026-10-31T00:01:00+01:00", "delay": -2}},
      {"number": "7", "stop": {"arrival": "2026-10-31T12:00:00+01:00", "delay": 4,
       "prognosis": {"arrival": "2026-10-31T12:04:00+01:00"}}},
      {"name": "Bus 1", "stop": {"departure": "2026-10-31T12:30:00+01:00", "delay": null}},
      {"number": "99", "stop": {"arrival": "2026-10-31T13:00:00+01:00"}}
    ]})json";
    NetworkResult transport = {};
    transport.job = NETWORK_ARRIVALS;
    assert(parseTransport(board, transport));
    assert(transport.count == 4);
    assert(strcmp(transport.arrivals[0].number, "11") == 0);
    assert(strcmp(transport.arrivals[0].time, "00:02") == 0);
    assert(strcmp(transport.arrivals[0].destination, "Bucheggplatz") == 0);
    assert(transport.arrivals[0].late);
    assert(strcmp(transport.arrivals[1].time, "23:59") == 0);
    assert(strcmp(transport.arrivals[1].destination, "Bahnhof \"Nord\"") == 0);
    assert(!transport.arrivals[1].late);
    assert(strcmp(transport.arrivals[2].time, "12:04") == 0); // No double delay.
    assert(strcmp(transport.arrivals[3].number, "Bus 1") == 0);
    assert(!transport.arrivals[3].late);
    assert(parseTransport(R"({"stationboard":[]})", transport) && transport.count == 0);
    assert(!parseTransport(R"({"error":"unavailable"})", transport));
    assert(!parseTransport("not JSON", transport));
    assert(parseTransport(R"({"stationboard":[{"number":"11","stop":{"arrival":"invalid"}}]})", transport));
    assert(transport.count == 0); // Never invent a departure time.

    char formatted[6];
    assert(!formatTransportTime("", 0, formatted));
    assert(!formatTransportTime("2026-10-31T25:99:00+01:00", 0, formatted));
    assert(formatTransportTime("2026-10-31T00:00:00+01:00", -1, formatted));
    assert(strcmp(formatted, "23:59") == 0);

    char shortText[4];
    copyTransportText(shortText, sizeof(shortText), "Örlikon");
    assert(strcmp(shortText, "Orl") == 0);
    std::string longName(1000, 'A');
    copyTransportText(shortText, sizeof(shortText), longName.c_str());
    assert(strcmp(shortText, "AAA") == 0);
    copyTransportText(shortText, 0, "ignored");
    std::cout << "Weather and transport regression checks passed.\n";
}
