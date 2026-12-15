#pragma once

#include <chrono>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

#include "json.hpp"

namespace bb {

using Json = nlohmann::json;
namespace fs = std::filesystem;

inline constexpr const char* kVersion = "0.1.0";
inline constexpr const char* kProtocolCurrent = "2026-07-28";
inline constexpr const char* kProtocolLegacy = "2025-11-25";

class BladeError : public std::runtime_error {
 public:
  BladeError(std::string error_code, const std::string& message)
      : std::runtime_error(message), code(std::move(error_code)) {}
  std::string code;
};

namespace util {
std::string utc_now();
std::string random_id(const std::string& prefix, std::size_t bytes = 8);
std::string sha256(const std::string& input);
std::string lower(std::string value);
std::string trim(std::string value);
std::string redact(std::string value);
std::string html_escape(const std::string& value);
std::string json_pointer_escape(const std::string& value);
std::size_t estimated_tokens(const std::string& value);
std::string read_file(const fs::path& path, std::size_t max_bytes = 16 * 1024 * 1024);
void atomic_write(const fs::path& path, const std::string& content);
fs::path home_dir();
fs::path default_data_dir();
fs::path executable_path();
std::string platform_name();
bool is_loopback(const std::string& host);
std::string extract_host(const std::string& target, const std::string& kind);
Json parse_json(const std::string& text);
}  // namespace util

class Scope {
 public:
  Scope() = default;
  explicit Scope(const fs::path& path);

  bool configured() const { return configured_; }
  const std::string& engagement() const { return engagement_; }
  int timeout_seconds() const { return timeout_seconds_; }
  int max_concurrency() const { return max_concurrency_; }
  std::size_t max_output_bytes() const { return max_output_bytes_; }
  bool requires_approval(const std::string& risk) const;
  void validate_target(const std::string& target, const std::string& kind) const;
  Json summary() const;

 private:
  bool configured_ = false;
  fs::path source_;
  std::string engagement_;
  std::vector<std::string> allow_;
  std::vector<std::string> deny_;
  std::vector<std::string> approval_risks_;
  int timeout_seconds_ = 60;
  int max_concurrency_ = 2;
  std::size_t max_output_bytes_ = 2 * 1024 * 1024;

  bool matches(const std::string& host, const std::string& rule) const;
};

class Store {
 public:
  explicit Store(fs::path data_dir);

  const fs::path& data_dir() const { return data_dir_; }
  Json snapshot() const;
  void transaction(const std::function<void(Json&)>& mutation);
  void audit(const std::string& event, const Json& details);
  std::string put_artifact(const std::string& bytes, const std::string& media_type,
                           const std::string& lineage);
  Json read_artifact(const std::string& id, std::size_t offset, std::size_t max_bytes,
                     bool redact_output) const;
  Json approve(const std::string& approval_id);
  Json status() const;

 private:
  fs::path data_dir_;
  fs::path state_path_;
  fs::path artifacts_dir_;
  Json state_;
  mutable std::mutex mutex_;

  void save_locked() const;
};

struct Adapter {
  Json manifest;
  fs::path source;
  std::string id;
  std::string executable;
};

class Registry {
 public:
  Registry() = default;
  explicit Registry(const fs::path& directory);

  void load(const fs::path& directory);
  std::vector<Adapter> list() const;
  Adapter get(const std::string& id) const;
  Json discover(const std::string& query, const std::string& category,
                bool available_only, std::size_t limit) const;
  Json describe(const std::string& id) const;
  Json coverage() const;
  std::optional<std::string> resolve_executable(const Adapter& adapter) const;
  std::size_t size() const { return adapters_.size(); }
  const fs::path& directory() const { return directory_; }

 private:
  fs::path directory_;
  std::map<std::string, Adapter> adapters_;
};

struct RunnerOptions {
  std::string runtime = "auto";
  std::string wsl_distro = "kali-linux";
  std::string container_image = "belhavenblade/kali-tools:0.1.0";
};

class Runner {
 public:
  Runner(const Registry& registry, const Scope& scope, Store& store, RunnerOptions options);
  Json execute(const std::string& adapter_id, const std::string& target,
               const Json& parameters, const std::string& approval_id,
               std::size_t preview_lines, std::size_t preview_chars,
               bool allow_cache = true);

 private:
  const Registry& registry_;
  const Scope& scope_;
  Store& store_;
  RunnerOptions options_;

  struct CacheEntry {
    std::chrono::steady_clock::time_point created;
    Json response;
  };
  mutable std::mutex cache_mutex_;
  std::unordered_map<std::string, CacheEntry> cache_;

  Json execute_builtin(const Adapter& adapter, const std::string& target,
                       const Json& parameters);
};

struct ServerOptions {
  fs::path adapters;
  fs::path data_dir;
  std::optional<fs::path> scope;
  RunnerOptions runner;
  std::string bind = "127.0.0.1";
  int port = 8765;
};

class BladeServer {
 public:
  explicit BladeServer(ServerOptions options);
  std::optional<Json> handle(const Json& request);
  int serve_stdio();
  int serve_http();
  Json doctor(bool probe_models) const;

 private:
  ServerOptions options_;
  Scope scope_;
  Store store_;
  Registry registry_;
  Runner runner_;
  bool initialized_ = false;

  Json call_tool(const std::string& name, const Json& arguments);
  Json list_tools() const;
  Json list_resources() const;
  Json read_resource(const std::string& uri) const;
  Json list_prompts() const;
  Json get_prompt(const std::string& name, const Json& arguments) const;
  Json server_info() const;
};

Json run_adapter_cli(const fs::path& adapters, const fs::path& data_dir,
                     const fs::path& scope, const RunnerOptions& options,
                     const std::string& adapter, const std::string& target,
                     const Json& parameters, const std::string& approval_id);
Json integrate_host(const std::string& host, const std::string& transport,
                    const std::optional<fs::path>& explicit_config,
                    const std::optional<fs::path>& scope,
                    const fs::path& adapters, const fs::path& data_dir,
                    const std::string& url, bool dry_run, bool remove = false);

}  // namespace bb
