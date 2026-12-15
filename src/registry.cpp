#include "belhaven.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <regex>
#include <set>
#include <sstream>

#ifndef _WIN32
#include <unistd.h>
#endif

namespace bb {

namespace {

std::vector<std::string> required_strings(const Json& object, const char* key) {
  if (!object.contains(key) || !object[key].is_array()) throw BladeError("invalid_adapter", std::string("Missing array: ") + key);
  std::vector<std::string> values;
  for (const auto& value : object[key]) {
    if (!value.is_string()) throw BladeError("invalid_adapter", std::string("Non-string array member: ") + key);
    values.push_back(value.get<std::string>());
  }
  return values;
}

bool current_platform_supported(const Adapter& adapter) {
  const auto platforms = adapter.manifest.value("platforms", Json::array());
  return std::find(platforms.begin(), platforms.end(), "all") != platforms.end() ||
         std::find(platforms.begin(), platforms.end(), util::platform_name()) != platforms.end();
}

}  // namespace

Registry::Registry(const fs::path& directory) { load(directory); }

void Registry::load(const fs::path& directory) {
  directory_ = fs::absolute(directory);
  adapters_.clear();
  if (!fs::is_directory(directory_)) throw BladeError("invalid_adapter", "Adapter directory not found: " + directory_.string());
  for (const auto& entry : fs::directory_iterator(directory_)) {
    if (!entry.is_regular_file() || entry.path().extension() != ".json") continue;
    Adapter adapter;
    adapter.source = entry.path();
    adapter.manifest = util::parse_json(util::read_file(entry.path(), 1024 * 1024));
    const auto& m = adapter.manifest;
    if (!m.is_object() || m.value("schema_version", 0) != 1)
      throw BladeError("invalid_adapter", "Unsupported adapter schema: " + entry.path().string());
    adapter.id = m.value("id", "");
    adapter.executable = m.value("executable", "");
    if (adapter.id.empty() || adapter.id.size() > 100 ||
        !std::regex_match(adapter.id, std::regex("[a-z0-9]+([._-][a-z0-9]+)*")))
      throw BladeError("invalid_adapter", "Invalid adapter ID in " + entry.path().string());
    for (const char* field : {"version", "summary", "category", "risk", "parser"})
      if (!m.contains(field) || !m[field].is_string() || m[field].get<std::string>().empty())
        throw BladeError("invalid_adapter", std::string("Missing adapter field ") + field + ": " + entry.path().string());
    const auto risk = m["risk"].get<std::string>();
    if (risk != "low" && risk != "medium" && risk != "high")
      throw BladeError("invalid_adapter", "Risk must be low, medium, or high: " + adapter.id);
    required_strings(m, "platforms");
    required_strings(m, "runtimes");
    if (m.value("builtin", false)) {
      adapter.executable = "builtin";
    } else {
      if (adapter.executable.empty() || adapter.executable.find_first_of("/\\") != std::string::npos)
        throw BladeError("invalid_adapter", "Executable must be a bare program name: " + adapter.id);
      required_strings(m, "command");
    }
    if (!m.contains("target") || !m["target"].is_object())
      throw BladeError("invalid_adapter", "Adapter requires a target descriptor: " + adapter.id);
    if (m.contains("parameters")) {
      if (!m["parameters"].is_array()) throw BladeError("invalid_adapter", "parameters must be an array: " + adapter.id);
      std::set<std::string> names;
      for (const auto& p : m["parameters"]) {
        if (!p.is_object() || !p.contains("name") || !p.contains("type") || !p.contains("description"))
          throw BladeError("invalid_adapter", "Each parameter needs name, type, and description: " + adapter.id);
        const auto name = p["name"].get<std::string>();
        if (name.empty() || name.size() > 40 || name.front() < 'a' || name.front() > 'z' ||
            !std::all_of(name.begin(), name.end(), [](unsigned char c){return std::islower(c) || std::isdigit(c) || c == '_';}))
          throw BladeError("invalid_adapter", "Invalid parameter name: " + name);
        if (!names.insert(name).second) throw BladeError("invalid_adapter", "Duplicate parameter: " + name);
        const auto type = p["type"].get<std::string>();
        if (type != "string" && type != "integer" && type != "boolean")
          throw BladeError("invalid_adapter", "Unsupported parameter type: " + type);
      }
    }
    if (!adapters_.emplace(adapter.id, std::move(adapter)).second)
      throw BladeError("invalid_adapter", "Duplicate adapter ID: " + entry.path().string());
  }
}

std::vector<Adapter> Registry::list() const {
  std::vector<Adapter> result;
  for (const auto& [_, adapter] : adapters_) result.push_back(adapter);
  return result;
}

Adapter Registry::get(const std::string& id) const {
  const auto it = adapters_.find(id);
  if (it == adapters_.end()) throw BladeError("not_found", "Unknown adapter: " + id);
  return it->second;
}

std::optional<std::string> Registry::resolve_executable(const Adapter& adapter) const {
  if (adapter.manifest.value("builtin", false)) return std::string("builtin");
  if (!current_platform_supported(adapter)) return std::nullopt;
  const char* path = std::getenv("PATH");
  if (!path) return std::nullopt;
#ifdef _WIN32
  const char separator = ';';
  const std::vector<std::string> extensions = {".exe", ".com"};
#else
  const char separator = ':';
  const std::vector<std::string> extensions = {""};
#endif
  std::stringstream stream(path); std::string directory;
  while (std::getline(stream, directory, separator)) {
    if (directory.empty()) directory = ".";
    for (const auto& extension : extensions) {
      fs::path candidate = fs::path(directory) / (adapter.executable + extension);
      std::error_code ec;
      if (!fs::is_regular_file(candidate, ec)) continue;
#ifdef _WIN32
      return candidate.string();
#else
      if (::access(candidate.c_str(), X_OK) == 0) return candidate.string();
#endif
    }
  }
  return std::nullopt;
}

Json Registry::discover(const std::string& query, const std::string& category,
                        bool available_only, std::size_t limit) const {
  limit = std::max<std::size_t>(1, std::min<std::size_t>(limit, 50));
  std::vector<std::pair<int, Json>> matches;
  std::stringstream words(util::lower(query)); std::string word;
  std::vector<std::string> terms;
  while (words >> word) terms.push_back(word);
  for (const auto& [id, adapter] : adapters_) {
    const auto& m = adapter.manifest;
    if (!category.empty() && m["category"].get<std::string>() != category) continue;
    const bool available = resolve_executable(adapter).has_value();
    if (available_only && !available) continue;
    int score = terms.empty() ? 1 : 0;
    const auto haystack = util::lower(id + " " + m["summary"].get<std::string>() + " " +
                                      m.value("tags", Json::array()).dump());
    for (const auto& term : terms) {
      if (util::lower(id).find(term) != std::string::npos) score += 50;
      else if (haystack.find(term) != std::string::npos) score += 15;
    }
    if (score == 0) continue;
    matches.push_back({score, {{"id", id}, {"version", m["version"]},
        {"summary", m["summary"]}, {"category", m["category"]}, {"risk", m["risk"]},
        {"available", available}, {"platform_supported", current_platform_supported(adapter)},
        {"runtimes", m["runtimes"]}}});
  }
  std::stable_sort(matches.begin(), matches.end(), [](const auto& a, const auto& b){
    if (a.first != b.first) return a.first > b.first;
    return a.second["id"].template get<std::string>() < b.second["id"].template get<std::string>();
  });
  Json result = Json::array();
  for (std::size_t i = 0; i < std::min(limit, matches.size()); ++i) result.push_back(matches[i].second);
  return {{"adapters", result}, {"returned", result.size()}, {"total_matches", matches.size()},
          {"next", "Call belhaven_describe with one selected ID to load its complete input schema."}};
}

Json Registry::describe(const std::string& id) const {
  const auto adapter = get(id);
  Json properties = Json::object();
  Json required = Json::array();
  if (adapter.manifest["target"].value("required", false)) {
    properties["target"] = {{"type", "string"}, {"description", "Authorized target. Kind: " + adapter.manifest["target"].value("kind", "host")}};
    required.push_back("target");
  }
  for (const auto& p : adapter.manifest.value("parameters", Json::array())) {
    Json schema = {{"type", p["type"]}, {"description", p["description"]}};
    for (const char* key : {"minimum", "maximum", "default", "enum", "pattern"})
      if (p.contains(key)) schema[key] = p[key];
    properties[p["name"].get<std::string>()] = schema;
    if (p.value("required", false)) required.push_back(p["name"].get<std::string>());
  }
  return {{"adapter", adapter.manifest}, {"resolved_executable", resolve_executable(adapter)},
          {"input_schema", {{"type", "object"}, {"properties", properties}, {"required", required},
                             {"additionalProperties", false}}}};
}

Json Registry::coverage() const {
  Json categories = Json::object();
  std::size_t available = 0;
  for (const auto& [id, adapter] : adapters_) {
    const auto category = adapter.manifest["category"].get<std::string>();
    const bool present = resolve_executable(adapter).has_value();
    if (present) ++available;
    if (!categories.contains(category)) categories[category] = {{"adapters", 0}, {"available", 0}};
    categories[category]["adapters"] = categories[category]["adapters"].get<int>() + 1;
    if (present) categories[category]["available"] = categories[category]["available"].get<int>() + 1;
  }
  return {{"adapter_directory", directory_.string()}, {"registered_adapters", adapters_.size()},
          {"available_on_path", available}, {"categories", categories},
          {"warning", "Coverage describes curated BelhavenBlade adapters, not every executable in Kali Linux."}};
}

}  // namespace bb
