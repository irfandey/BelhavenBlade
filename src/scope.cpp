#include "belhaven.hpp"

#include <algorithm>
#include <array>
#include <sstream>

#ifdef _WIN32
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#endif

namespace bb {

namespace {

bool parse_ip(const std::string& value, int& family, std::array<unsigned char, 16>& bytes) {
  bytes.fill(0);
#ifdef _WIN32
  if (InetPtonA(AF_INET, value.c_str(), bytes.data()) == 1) { family = AF_INET; return true; }
  if (InetPtonA(AF_INET6, value.c_str(), bytes.data()) == 1) { family = AF_INET6; return true; }
#else
  if (inet_pton(AF_INET, value.c_str(), bytes.data()) == 1) { family = AF_INET; return true; }
  if (inet_pton(AF_INET6, value.c_str(), bytes.data()) == 1) { family = AF_INET6; return true; }
#endif
  return false;
}

bool cidr_match(const std::string& host, const std::string& rule) {
  const auto slash = rule.find('/');
  if (slash == std::string::npos) return false;
  const auto network = rule.substr(0, slash);
  int family_a = 0, family_b = 0;
  std::array<unsigned char, 16> a{}, b{};
  if (!parse_ip(host, family_a, a) || !parse_ip(network, family_b, b) || family_a != family_b) return false;
  int bits = -1;
  try { bits = std::stoi(rule.substr(slash + 1)); } catch (...) { return false; }
  const int width = family_a == AF_INET ? 32 : 128;
  const int count = family_a == AF_INET ? 4 : 16;
  if (bits < 0 || bits > width) return false;
  for (int i = 0; i < count; ++i) {
    const int remaining = bits - i * 8;
    const unsigned char mask = remaining >= 8 ? 0xff : remaining <= 0 ? 0 : static_cast<unsigned char>(0xff << (8 - remaining));
    if ((a[static_cast<std::size_t>(i)] & mask) != (b[static_cast<std::size_t>(i)] & mask)) return false;
  }
  return true;
}

std::vector<std::string> string_array(const Json& parent, const char* key, const std::vector<std::string>& fallback = {}) {
  if (!parent.contains(key)) return fallback;
  if (!parent.at(key).is_array()) throw BladeError("invalid_scope", std::string("Scope field must be an array: ") + key);
  std::vector<std::string> result;
  for (const auto& item : parent.at(key)) {
    if (!item.is_string()) throw BladeError("invalid_scope", std::string("Scope array entries must be strings: ") + key);
    result.push_back(item.get<std::string>());
  }
  return result;
}

int bounded_int(const Json& parent, const char* key, int fallback, int low, int high) {
  if (!parent.contains(key)) return fallback;
  if (!parent.at(key).is_number_integer()) throw BladeError("invalid_scope", std::string("Expected integer: ") + key);
  const int value = parent.at(key).get<int>();
  if (value < low || value > high) throw BladeError("invalid_scope", std::string("Out-of-range scope limit: ") + key);
  return value;
}

}  // namespace

Scope::Scope(const fs::path& path) : configured_(true), source_(fs::absolute(path)) {
  const auto root = util::parse_json(util::read_file(path, 1024 * 1024));
  if (!root.is_object() || root.value("schema_version", 0) != 1)
    throw BladeError("invalid_scope", "Scope must be an object with schema_version = 1.");
  engagement_ = root.value("engagement", "");
  if (engagement_.empty() || engagement_.size() > 128)
    throw BladeError("invalid_scope", "Scope requires a short, non-empty engagement name.");
  if (!root.contains("authorization") || !root["authorization"].is_object() ||
      !root["authorization"].value("confirmed", false))
    throw BladeError("authorization_required", "Scope authorization.confirmed must be true. Confirm only systems you are authorized to test.");
  allow_ = string_array(root, "allow");
  deny_ = string_array(root, "deny");
  if (allow_.empty()) throw BladeError("invalid_scope", "Scope must contain at least one allow rule.");
  if (root.contains("limits")) {
    const auto& limits = root["limits"];
    timeout_seconds_ = bounded_int(limits, "timeout_seconds", 60, 1, 900);
    max_concurrency_ = bounded_int(limits, "max_concurrency", 2, 1, 32);
    const auto output = bounded_int(limits, "max_output_bytes", 2 * 1024 * 1024, 1024, 64 * 1024 * 1024);
    max_output_bytes_ = static_cast<std::size_t>(output);
  }
  if (root.contains("approval") && root["approval"].is_object())
    approval_risks_ = string_array(root["approval"], "risks", {"high"});
  else
    approval_risks_ = {"high"};
}

bool Scope::requires_approval(const std::string& risk) const {
  return std::find(approval_risks_.begin(), approval_risks_.end(), util::lower(risk)) != approval_risks_.end();
}

bool Scope::matches(const std::string& host, const std::string& raw_rule) const {
  auto rule = util::lower(util::trim(raw_rule));
  if (rule.empty()) return false;
  if (rule.find("://") != std::string::npos) {
    try { rule = util::extract_host(rule, "url"); } catch (...) { return false; }
  }
  if (rule.find('/') != std::string::npos) return cidr_match(host, rule);
  if (rule.starts_with("*.")) {
    const auto suffix = rule.substr(2);
    return host.size() > suffix.size() && host.ends_with("." + suffix);
  }
  if (rule.starts_with(".")) {
    const auto suffix = rule.substr(1);
    return host == suffix || (host.size() > suffix.size() && host.ends_with("." + suffix));
  }
  if (!rule.empty() && rule.back() == '.') rule.pop_back();
  return host == rule;
}

void Scope::validate_target(const std::string& target, const std::string& kind) const {
  if (!configured_) throw BladeError("scope_required", "Execution requires --scope with an explicitly confirmed authorization manifest.");
  const auto host = util::extract_host(target, kind);
  for (const auto& rule : deny_)
    if (matches(host, rule)) throw BladeError("out_of_scope", "Denied by an explicit scope exclusion: " + host);
  for (const auto& rule : allow_)
    if (matches(host, rule)) return;
  throw BladeError("out_of_scope", "Target is not in the allowlist: " + host);
}

Json Scope::summary() const {
  return {{"configured", configured_},
          {"engagement", engagement_},
          {"source", configured_ ? fs::absolute(source_).string() : ""},
          {"allow", allow_}, {"deny", deny_},
          {"limits", {{"timeout_seconds", timeout_seconds_},
                       {"max_concurrency", max_concurrency_},
                       {"max_output_bytes", max_output_bytes_}}},
          {"approval_risks", approval_risks_}};
}

}  // namespace bb
