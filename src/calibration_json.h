#pragma once

#include <ArduinoJson.h>
#include <cJSON.h>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <limits>

namespace CalibrationJson {

// ArduinoJson can parse short decimals as float even with ARDUINOJSON_USE_DOUBLE.
// Recover only the equation fields with ESP-IDF's double parser. The original
// document still controls which fields exist and whether they are numeric.
inline bool readEquation(JsonObject equation, const cJSON *source) {
    for (const char *key : {"x0", "x1", "x2"}) {
        if (!equation[key].is<double>()) continue;
        const cJSON *number = cJSON_GetObjectItemCaseSensitive(source, key);
        if (!cJSON_IsNumber(number) || !std::isfinite(number->valuedouble)) return false;
        equation[key] = number->valuedouble;
    }
    return true;
}

// Manual edits put the equation at the root. Imports nest it under
// "coefficients", and the settings file nests one under each color.
inline DeserializationError parse(JsonDocument &doc, const char *json) {
    DeserializationError error = deserializeJson(doc, json);
    if (error) return error;

    cJSON *root = cJSON_Parse(json);
    if (!root) return DeserializationError::InvalidInput;
    JsonObject object = doc.as<JsonObject>();
    bool valid = readEquation(object, root);
    for (JsonPair entry : object) {
        if (valid && entry.value().is<JsonObject>()) {
            const cJSON *child = cJSON_GetObjectItemCaseSensitive(root, entry.key().c_str());
            valid = readEquation(entry.value().as<JsonObject>(), child);
        }
    }
    cJSON_Delete(root);
    if (!valid) return DeserializationError::InvalidInput;
    return doc.overflowed() ? DeserializationError::NoMemory : DeserializationError::Ok;
}

// The default serializer can round to six decimal places. Emit a numeric
// JSON token with enough digits to recover the same double on the next read.
inline void writeCoefficient(JsonObject equation, const char *key, double value) {
    char number[32];
    if (!std::isfinite(value)) {
        equation[key] = nullptr;
        return;
    }
    std::snprintf(number, sizeof(number), "%.*g", std::numeric_limits<double>::max_digits10, value);
    equation[key] = serialized(number);
}

} // namespace CalibrationJson
