#pragma once

// cJSON is supplied by the ESP32 Arduino core. Keep parsing independent of
// drawing and Wi-Fi so it can be checked with saved responses on a computer.
#include <cJSON.h>
#include <cmath>
#include <cstdio>
#include <cstring>

enum NetworkJob
{
    NETWORK_WEATHER,
    NETWORK_TRAMS,
    NETWORK_ARRIVALS,
    NETWORK_JOB_COUNT
};

struct ArrivalRecord
{
    char category[12];
    char number[12];
    char destination[96];
    char time[6];
    bool late;
};

// Queues copy fixed-size records, never String objects shared across tasks.
struct NetworkResult
{
    NetworkJob job;
    bool success;
    int weatherCode;
    int dailyWeatherCode;
    int highTemperature;
    int lowTemperature;
    float rain;
    int count;
    ArrivalRecord arrivals[4];
};

inline const cJSON *jsonField(const cJSON *object, const char *name)
{
    return cJSON_GetObjectItemCaseSensitive(object, name);
}

inline const char *jsonText(const cJSON *object, const char *name)
{
    const cJSON *value = jsonField(object, name);
    return cJSON_IsString(value) && value->valuestring ? value->valuestring : "";
}

inline void copyTransportText(char *output, size_t capacity, const char *input)
{
    // The panel's built-in font uses single-byte characters. cJSON has
    // already decoded JSON escapes; transliterate common Swiss place names.
    const char *prefix = "Z\xc3\xbcrich, ";
    if (strncmp(input, prefix, strlen(prefix)) == 0)
    {
        input += strlen(prefix);
    }
    size_t used = 0;
    while (*input && used + 1 < capacity)
    {
        unsigned char first = (unsigned char)*input++;
        char character = first < 128 ? char(first) : '?';
        if (first == 0xc3 && *input)
        {
            unsigned char second = (unsigned char)*input++;
            switch (second)
            {
            case 0xa4: character = 'a'; break;
            case 0xb6: character = 'o'; break;
            case 0xbc: character = 'u'; break;
            case 0x84: character = 'A'; break;
            case 0x96: character = 'O'; break;
            case 0x9c: character = 'U'; break;
            case 0xa9: case 0xa8: character = 'e'; break;
            case 0x9f: character = 's'; break;
            }
        }
        else if (first >= 128)
        {
            while (((unsigned char)*input & 0xc0) == 0x80) ++input;
        }
        output[used++] = character;
    }
    if (capacity) output[used] = '\0';
}

inline bool formatTransportTime(const char *timestamp, int delayMinutes, char output[6])
{
    const char *time = strchr(timestamp, 'T');
    int hours = -1, minutes = -1;
    if (!time || sscanf(time + 1, "%2d:%2d", &hours, &minutes) != 2 ||
        hours < 0 || hours > 23 || minutes < 0 || minutes > 59)
    {
        return false;
    }
    int total = ((hours * 60 + minutes + delayMinutes) % 1440 + 1440) % 1440;
    snprintf(output, 6, "%02d:%02d", total / 60, total % 60);
    return true;
}

inline bool parseWeather(const char *payload, NetworkResult &result)
{
    cJSON *root = cJSON_Parse(payload);
    if (!root) return false;
    const cJSON *daily = jsonField(root, "daily");
    const cJSON *code = cJSON_GetArrayItem(jsonField(daily, "weather_code"), 0);
    const cJSON *high = cJSON_GetArrayItem(jsonField(daily, "temperature_2m_max"), 0);
    const cJSON *low = cJSON_GetArrayItem(jsonField(daily, "temperature_2m_min"), 0);
    const cJSON *rain = cJSON_GetArrayItem(jsonField(daily, "precipitation_sum"), 0);
    bool valid = cJSON_IsNumber(code) && cJSON_IsNumber(high) &&
                 cJSON_IsNumber(low) && cJSON_IsNumber(rain);
    if (valid)
    {
        const cJSON *currentCode = jsonField(jsonField(root, "current"), "weather_code");
        result.weatherCode = cJSON_IsNumber(currentCode) ? currentCode->valueint : code->valueint;
        result.highTemperature = int(std::lround(high->valuedouble));
        result.lowTemperature = int(std::lround(low->valuedouble));
        result.rain = float(rain->valuedouble);
        // The daily summary and the current icon can have different codes.
        result.dailyWeatherCode = code->valueint;
    }
    cJSON_Delete(root);
    return valid;
}

inline bool parseTransport(const char *payload, NetworkResult &result)
{
    cJSON *root = cJSON_Parse(payload);
    if (!root) return false;
    const cJSON *board = jsonField(root, "stationboard");
    if (!cJSON_IsArray(board))
    {
        cJSON_Delete(root);
        return false;
    }
    result.count = 0;
    const cJSON *entry;
    cJSON_ArrayForEach(entry, board)
    {
        if (result.count >= 4) break;
        const cJSON *stop = jsonField(entry, "stop");
        const char *timestamp = jsonText(stop, result.job == NETWORK_ARRIVALS ? "arrival" : "departure");
        if (!*timestamp) timestamp = jsonText(stop, "departure");
        const char *line = jsonText(entry, "number");
        if (!*line) line = jsonText(entry, "name");
        if (!*line) continue;

        ArrivalRecord record = {};
        const cJSON *delayValue = jsonField(stop, "delay");
        int delay = cJSON_IsNumber(delayValue) ? delayValue->valueint : 0;
        // Prefer the actual prediction when available; never add delay twice.
        const cJSON *prognosis = jsonField(stop, "prognosis");
        const char *predicted = jsonText(prognosis, result.job == NETWORK_ARRIVALS ? "arrival" : "departure");
        if (*predicted)
        {
            if (!formatTransportTime(predicted, 0, record.time)) continue;
        }
        else if (!formatTransportTime(timestamp, delay, record.time)) continue;
        copyTransportText(record.category, sizeof(record.category), jsonText(entry, "category"));
        copyTransportText(record.number, sizeof(record.number), line);
        copyTransportText(record.destination, sizeof(record.destination), jsonText(entry, "to"));
        record.late = delay > 0;
        result.arrivals[result.count++] = record;
    }
    cJSON_Delete(root);
    return true;
}
