#include "belhaven.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <random>
#include <regex>
#include <sstream>

#ifdef _WIN32
#include <windows.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace bb::util {

namespace {

// Small, self-contained SHA-256 implementation. Evidence identity must not
// depend on an optional TLS/crypto package.
constexpr std::array<uint32_t, 64> kSha = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};

inline uint32_t rotr(uint32_t x, uint32_t n) { return (x >> n) | (x << (32 - n)); }

bool ip_bytes(const std::string& host, int family, unsigned char* out) {
#ifdef _WIN32
  return InetPtonA(family, host.c_str(), out) == 1;
#else
  return inet_pton(family, host.c_str(), out) == 1;
#endif
}

}  // namespace

std::string sha256(const std::string& input) {
  std::array<uint32_t, 8> h = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
                               0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
  std::vector<uint8_t> data(input.begin(), input.end());
  const uint64_t bits = static_cast<uint64_t>(data.size()) * 8;
  data.push_back(0x80);
  while ((data.size() % 64) != 56) data.push_back(0);
  for (int i = 7; i >= 0; --i) data.push_back(static_cast<uint8_t>(bits >> (i * 8)));

  for (std::size_t block = 0; block < data.size(); block += 64) {
    std::array<uint32_t, 64> w{};
    for (std::size_t i = 0; i < 16; ++i) {
      const auto* p = data.data() + block + i * 4;
      w[i] = (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
    }
    for (std::size_t i = 16; i < 64; ++i) {
      const uint32_t s0 = rotr(w[i-15],7) ^ rotr(w[i-15],18) ^ (w[i-15] >> 3);
      const uint32_t s1 = rotr(w[i-2],17) ^ rotr(w[i-2],19) ^ (w[i-2] >> 10);
      w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    uint32_t a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],hh=h[7];
    for (std::size_t i = 0; i < 64; ++i) {
      const uint32_t s1 = rotr(e,6) ^ rotr(e,11) ^ rotr(e,25);
      const uint32_t ch = (e & f) ^ (~e & g);
      const uint32_t t1 = hh + s1 + ch + kSha[i] + w[i];
      const uint32_t s0 = rotr(a,2) ^ rotr(a,13) ^ rotr(a,22);
      const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
      const uint32_t t2 = s0 + maj;
      hh=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
    }
    for (std::size_t i=0;i<8;++i) h[i] += std::array<uint32_t,8>{a,b,c,d,e,f,g,hh}[i];
  }
  std::ostringstream out;
  out << std::hex << std::setfill('0');
  for (auto x : h) out << std::setw(8) << x;
  return out.str();
}

std::string utc_now() {
  const auto now = std::chrono::system_clock::now();
  const std::time_t t = std::chrono::system_clock::to_time_t(now);
  std::tm tm{};
#ifdef _WIN32
  gmtime_s(&tm, &t);
#else
  gmtime_r(&t, &tm);
#endif
  char buffer[32];
  std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &tm);
  return buffer;
}

std::string random_id(const std::string& prefix, std::size_t bytes) {
  std::random_device rd;
  std::mt19937_64 gen((uint64_t(rd()) << 32) ^ rd() ^
                      static_cast<uint64_t>(std::chrono::high_resolution_clock::now().time_since_epoch().count()));
  static constexpr char hex[] = "0123456789abcdef";
  std::string out = prefix;
  for (std::size_t i = 0; i < bytes; ++i) {
    const auto n = static_cast<unsigned>(gen() & 0xff);
    out.push_back(hex[n >> 4]); out.push_back(hex[n & 15]);
  }
  return out;
}

std::string lower(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c){ return char(std::tolower(c)); });
  return value;
}

std::string trim(std::string value) {
  auto ws = [](unsigned char c){ return std::isspace(c) != 0; };
  value.erase(value.begin(), std::find_if(value.begin(), value.end(), [&](char c){return !ws(c);}));
  value.erase(std::find_if(value.rbegin(), value.rend(), [&](char c){return !ws(c);}).base(), value.end());
  return value;
}

std::string redact(std::string value) {
  try {
    const auto insensitive = std::regex_constants::ECMAScript | std::regex_constants::icase;
    value = std::regex_replace(value, std::regex("bearer[ \\t]+[a-z0-9._~+/=-]+", insensitive), "Bearer [REDACTED]");
    value = std::regex_replace(value,
        std::regex("(api[_-]?key|access[_-]?token|secret|password|passwd)([ \\t]*[:=][ \\t]*)([^ \\t,;\\\"']+)", insensitive),
        "$1$2[REDACTED]");
    value = std::regex_replace(value, std::regex("(authorization\\s*:\\s*)([^\\r\\n]+)", insensitive), "$1[REDACTED]");
  } catch (...) {
    return "[REDACTION ERROR: retrieve the raw artifact only in a trusted local context]";
  }
  return value;
}

std::string html_escape(const std::string& value) {
  std::string out; out.reserve(value.size());
  for (char c : value) {
    switch(c) { case '&':out += "&amp;";break; case '<':out += "&lt;";break;
      case '>':out += "&gt;";break; case '\"':out += "&quot;";break;
      case '\'':out += "&#39;";break; default:out.push_back(c); }
  }
  return out;
}

std::string json_pointer_escape(const std::string& value) {
  std::string out;
  for (char c : value) { if (c=='~') out += "~0"; else if (c=='/') out += "~1"; else out.push_back(c); }
  return out;
}

std::size_t estimated_tokens(const std::string& value) { return (value.size() + 3) / 4; }

std::string read_file(const fs::path& path, std::size_t max_bytes) {
  std::ifstream in(path, std::ios::binary | std::ios::ate);
  if (!in) throw BladeError("io_error", "Cannot read: " + path.string());
  const auto size = in.tellg();
  if (size < 0 || static_cast<uint64_t>(size) > max_bytes)
    throw BladeError("file_too_large", "File exceeds the configured read limit: " + path.string());
  std::string data(static_cast<std::size_t>(size), '\0');
  in.seekg(0);
  if (!data.empty()) in.read(data.data(), static_cast<std::streamsize>(data.size()));
  if (!in && !data.empty()) throw BladeError("io_error", "Incomplete read: " + path.string());
  return data;
}

void atomic_write(const fs::path& path, const std::string& content) {
  fs::create_directories(path.parent_path());
  const fs::path temp = path.string() + ".tmp-" + random_id("", 4);
  {
    std::ofstream out(temp, std::ios::binary | std::ios::trunc);
    if (!out) throw BladeError("io_error", "Cannot create temporary file: " + temp.string());
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
    out.flush();
    if (!out) { fs::remove(temp); throw BladeError("io_error", "Cannot write: " + temp.string()); }
  }
  try {
#ifdef _WIN32
    if (MoveFileExW(temp.wstring().c_str(), path.wstring().c_str(),
                    MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) == 0)
      throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "MoveFileExW");
#else
    fs::rename(temp, path);
#endif
  } catch (...) { fs::remove(temp); throw; }
}

fs::path home_dir() {
#ifdef _WIN32
  if (const char* p = std::getenv("USERPROFILE")) return fs::path(p);
#else
  if (const char* p = std::getenv("HOME")) return fs::path(p);
#endif
  throw BladeError("configuration_error", "Cannot determine the user home directory");
}

fs::path default_data_dir() {
  if (const char* p = std::getenv("BELHAVENBLADE_DATA_DIR")) return fs::path(p);
#ifdef _WIN32
  if (const char* p = std::getenv("LOCALAPPDATA")) return fs::path(p) / "BelhavenBlade";
  return home_dir() / "AppData" / "Local" / "BelhavenBlade";
#else
  if (const char* p = std::getenv("XDG_STATE_HOME")) return fs::path(p) / "belhavenblade";
  return home_dir() / ".local" / "state" / "belhavenblade";
#endif
}

fs::path executable_path() {
#ifdef _WIN32
  std::wstring buffer(32768, L'\0');
  const auto n = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
  if (n == 0 || n == buffer.size()) throw BladeError("io_error", "Cannot determine executable path");
  buffer.resize(n); return fs::path(buffer);
#else
  std::vector<char> buffer(4096);
  const auto n = ::readlink("/proc/self/exe", buffer.data(), buffer.size()-1);
  if (n > 0) return fs::path(std::string(buffer.data(), static_cast<std::size_t>(n)));
  return fs::absolute("belhavenblade");
#endif
}

std::string platform_name() {
#ifdef _WIN32
  return "windows";
#elif defined(__linux__)
  return "linux";
#elif defined(__APPLE__)
  return "macos";
#else
  return "unknown";
#endif
}

bool is_loopback(const std::string& host) {
  auto h = lower(trim(host));
  if (h.size() >= 2 && h.front() == '[' && h.back() == ']') h = h.substr(1, h.size() - 2);
  if (h == "localhost" || h == "::1") return true;
  std::array<unsigned char, 16> ip{};
  return ip_bytes(h, AF_INET, ip.data()) && ip[0] == 127;
}

std::string extract_host(const std::string& raw_target, const std::string& kind) {
  std::string target = trim(raw_target);
  if (target.empty() || target.size() > 2048 || target.front() == '-')
    throw BladeError("invalid_target", "Target is empty, too long, or starts with '-'.");
  for (unsigned char c : target)
    if (c < 0x20 || c == 0x7f || c == '\\' || c == '"' || c == '\'')
      throw BladeError("invalid_target", "Target contains a forbidden control or quoting character.");

  if (kind == "url") {
    const auto scheme = target.find("://");
    if (scheme == std::string::npos) throw BladeError("invalid_target", "URL targets must include http:// or https://.");
    const auto protocol = lower(target.substr(0, scheme));
    if (protocol != "http" && protocol != "https")
      throw BladeError("invalid_target", "Only HTTP and HTTPS URL targets are allowed.");
    target = target.substr(scheme + 3);
    const auto end = target.find_first_of("/?#");
    target = target.substr(0, end);
    if (target.find('@') != std::string::npos)
      throw BladeError("invalid_target", "Credentials in URLs are not accepted.");
  }

  if (!target.empty() && target.front() == '[') {
    const auto close = target.find(']');
    if (close == std::string::npos) throw BladeError("invalid_target", "Invalid bracketed IPv6 target.");
    target = target.substr(1, close - 1);
  } else {
    // Remove a numeric port from host:port and URL authority forms.
    const auto colon = target.rfind(':');
    if (colon != std::string::npos && target.find(':') == colon) {
      const auto port = target.substr(colon + 1);
      if (!port.empty() && std::all_of(port.begin(), port.end(), [](unsigned char c){return std::isdigit(c);}))
        target = target.substr(0, colon);
    }
  }
  target = lower(trim(target));
  if (!target.empty() && target.back() == '.') target.pop_back();
  if (target.empty() || target.size() > 253 || target.find('%') != std::string::npos)
    throw BladeError("invalid_target", "Target host is empty or invalid.");

  std::array<unsigned char, 16> ip{};
  if (ip_bytes(target, AF_INET, ip.data()) || ip_bytes(target, AF_INET6, ip.data())) return target;
  if (target.find("..") != std::string::npos) throw BladeError("invalid_target", "Invalid DNS name.");
  for (unsigned char c : target)
    if (!(std::isalnum(c) || c == '.' || c == '-'))
      throw BladeError("invalid_target", "DNS targets may contain only letters, digits, dots, and hyphens.");
  std::stringstream ss(target); std::string label;
  while (std::getline(ss, label, '.')) {
    if (label.empty() || label.front() == '-' || label.back() == '-')
      throw BladeError("invalid_target", "Invalid DNS label.");
  }
  return target;
}

Json parse_json(const std::string& text) {
  try { return Json::parse(text); }
  catch (const std::exception& e) { throw BladeError("invalid_json", std::string("Invalid JSON: ") + e.what()); }
}

}  // namespace bb::util
