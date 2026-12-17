#include "mcp_schema.h"

namespace {

bool matchesType(const nlohmann::json& value, const std::string& type) {
  if (type == "object") return value.is_object();
  if (type == "array") return value.is_array();
  if (type == "string") return value.is_string();
  if (type == "integer") return value.is_number_integer() || value.is_number_unsigned();
  if (type == "number") return value.is_number();
  if (type == "boolean") return value.is_boolean();
  if (type == "null") return value.is_null();
  return false;
}

bool typeMatches(const nlohmann::json& value, const nlohmann::json& typeSpec) {
  if (typeSpec.is_string()) {
    return matchesType(value, typeSpec.get<std::string>());
  }
  if (typeSpec.is_array()) {
    for (std::size_t i = 0; i < typeSpec.size(); i++) {
      if (typeSpec[i].is_string() &&
          matchesType(value, typeSpec[i].get<std::string>())) {
        return true;
      }
    }
    return false;
  }
  return true;
}

std::string typeName(const nlohmann::json& value) {
  if (value.is_object()) return "object";
  if (value.is_array()) return "array";
  if (value.is_string()) return "string";
  if (value.is_boolean()) return "boolean";
  if (value.is_number_integer() || value.is_number_unsigned()) return "integer";
  if (value.is_number()) return "number";
  if (value.is_null()) return "null";
  return "unknown";
}

bool validateObject(const nlohmann::json& schema, const nlohmann::json& value,
                    const std::string& path, std::string& error) {
  if (schema.contains("required") && schema["required"].is_array()) {
    for (std::size_t i = 0; i < schema["required"].size(); i++) {
      std::string key = schema["required"][i].get<std::string>();
      if (!value.contains(key)) {
        error = path + ": missing required property '" + key + "'";
        return false;
      }
    }
  }

  const nlohmann::json& properties =
      schema.contains("properties") ? schema["properties"]
                                    : nlohmann::json::object();
  if (schema.contains("additionalProperties") &&
      schema["additionalProperties"].is_boolean() &&
      !schema["additionalProperties"].get<bool>()) {
    for (nlohmann::json::const_iterator it = value.begin(); it != value.end();
         ++it) {
      if (!properties.contains(it.key())) {
        error = path + ": unknown property '" + it.key() + "'";
        return false;
      }
    }
  }

  for (nlohmann::json::const_iterator it = properties.begin();
       it != properties.end(); ++it) {
    if (!value.contains(it.key())) continue;
    std::string childPath = path + "." + it.key();
    if (!validateMcpSchema(it.value(), value[it.key()], childPath, error)) {
      return false;
    }
  }
  return true;
}

}  // namespace

bool validateMcpSchema(const nlohmann::json& schema,
                       const nlohmann::json& value, const std::string& path,
                       std::string& error) {
  if (!schema.is_object()) {
    error = path + ": schema is not an object";
    return false;
  }

  if (schema.contains("type")) {
    if (!typeMatches(value, schema["type"])) {
      error = path + ": expected " +
              (schema["type"].is_string()
                   ? schema["type"].get<std::string>()
                   : std::string("another type")) +
              " but got " + typeName(value);
      return false;
    }
  }

  if (schema.contains("enum") && schema["enum"].is_array()) {
    bool found = false;
    for (std::size_t i = 0; i < schema["enum"].size(); i++) {
      if (value == schema["enum"][i]) {
        found = true;
        break;
      }
    }
    if (!found) {
      error = path + ": value is not one of the allowed enum values";
      return false;
    }
  }

  if (value.is_object()) {
    if (!validateObject(schema, value, path, error)) return false;
  }

  if (value.is_array()) {
    if (schema.contains("minItems") && schema["minItems"].is_number_integer() &&
        value.size() <
            static_cast<std::size_t>(schema["minItems"].get<int>())) {
      error = path + ": too few items";
      return false;
    }
    if (schema.contains("maxItems") && schema["maxItems"].is_number_integer() &&
        value.size() >
            static_cast<std::size_t>(schema["maxItems"].get<int>())) {
      error = path + ": too many items";
      return false;
    }
    if (schema.contains("items") && schema["items"].is_object()) {
      for (std::size_t i = 0; i < value.size(); i++) {
        if (!validateMcpSchema(schema["items"], value[i],
                               path + "[" + std::to_string(i) + "]", error)) {
          return false;
        }
      }
    }
  }

  if (value.is_string()) {
    std::size_t length = value.get<std::string>().size();
    if (schema.contains("minLength") &&
        schema["minLength"].is_number_integer() &&
        length < static_cast<std::size_t>(schema["minLength"].get<int>())) {
      error = path + ": string is shorter than minLength";
      return false;
    }
    if (schema.contains("maxLength") &&
        schema["maxLength"].is_number_integer() &&
        length > static_cast<std::size_t>(schema["maxLength"].get<int>())) {
      error = path + ": string is longer than maxLength";
      return false;
    }
  }

  if (value.is_number()) {
    double numeric = value.get<double>();
    if (schema.contains("minimum") && schema["minimum"].is_number() &&
        numeric < schema["minimum"].get<double>()) {
      error = path + ": value is below minimum";
      return false;
    }
    if (schema.contains("maximum") && schema["maximum"].is_number() &&
        numeric > schema["maximum"].get<double>()) {
      error = path + ": value is above maximum";
      return false;
    }
  }

  error.clear();
  return true;
}
