#include "belhaven.hpp"

#include <cstdlib>
#include <iostream>
#include <map>
#include <set>

namespace {

struct Cli {
  std::map<std::string, std::string> options;
  std::vector<std::string> positional;
};

Cli parse(int argc, char** argv, int start) {
  const std::set<std::string> flags = {"--help", "--probe-models", "--available-only", "--dry-run", "--remove"};
  const std::set<std::string> values = {"--adapters", "--data-dir", "--scope", "--transport", "--runtime",
      "--wsl-distro", "--container-image", "--bind", "--port", "--host", "--config", "--url", "--format",
      "--output", "--target", "--params", "--approval-id", "--query", "--category", "--file"};
  Cli cli;
  for (int i = start; i < argc; ++i) {
    std::string arg = argv[i];
    if (flags.contains(arg)) cli.options[arg] = "true";
    else if (values.contains(arg)) {
      if (i + 1 >= argc) throw bb::BladeError("cli_error", "Missing value after " + arg);
      cli.options[arg] = argv[++i];
    } else if (arg.starts_with("--")) {
      throw bb::BladeError("cli_error", "Unknown option: " + arg);
    } else {
      cli.positional.push_back(arg);
    }
  }
  return cli;
}

std::string option(const Cli& cli, const std::string& name, const std::string& fallback = "") {
  const auto it = cli.options.find(name); return it == cli.options.end() ? fallback : it->second;
}

bb::fs::path default_adapters() {
  if (const char* env = std::getenv("BELHAVENBLADE_ADAPTERS")) return bb::fs::path(env);
  const auto executable = bb::util::executable_path();
  const std::vector<bb::fs::path> candidates = {
      bb::fs::current_path() / "adapters",
      executable.parent_path() / "adapters",
      executable.parent_path() / ".." / "share" / "belhavenblade" / "adapters"};
  for (const auto& candidate : candidates) if (bb::fs::is_directory(candidate)) return candidate;
  return candidates.front();
}

bb::ServerOptions server_options(const Cli& cli) {
  bb::ServerOptions options;
  options.adapters = bb::fs::path(option(cli, "--adapters", default_adapters().string()));
  options.data_dir = bb::fs::path(option(cli, "--data-dir", bb::util::default_data_dir().string()));
  if (cli.options.contains("--scope")) options.scope = bb::fs::path(option(cli, "--scope"));
  options.runner.runtime = option(cli, "--runtime", "auto");
  options.runner.wsl_distro = option(cli, "--wsl-distro", "kali-linux");
  options.runner.container_image = option(cli, "--container-image", "belhavenblade/kali-tools:0.1.0");
  options.bind = option(cli, "--bind", "127.0.0.1");
  options.port = std::stoi(option(cli, "--port", "8765"));
  return options;
}

void print(const bb::Json& value) { std::cout << value.dump(2) << '\n'; }

void usage() {
  std::cout << R"(BelhavenBlade 0.1.0 — local-first, scoped security MCP

USAGE
  belhavenblade serve --scope SCOPE.json [options]
  belhavenblade doctor [--probe-models] [options]
  belhavenblade adapters [--query TEXT] [--available-only]
  belhavenblade run ADAPTER --scope SCOPE.json --target HOST [--params JSON]
  belhavenblade workflow --file WORKFLOW.json --scope SCOPE.json
  belhavenblade approve APPROVAL_ID [--data-dir PATH]
  belhavenblade report --format json|markdown|html [--output FILE]
  belhavenblade integrate --host ollama|opencode|lmstudio|omp|all [options]
  belhavenblade inventory
  belhavenblade version

SERVER OPTIONS
  --transport stdio|http       Default: stdio
  --adapters PATH              Adapter manifest directory
  --data-dir PATH              Local state and evidence directory
  --scope PATH                 Confirmed authorization manifest
  --runtime auto|native|wsl|container
  --wsl-distro NAME            Default: kali-linux
  --container-image IMAGE      Kali tools image for container runtime
  --bind ADDRESS               Default: 127.0.0.1
  --port PORT                  Default: 8765

INTEGRATION OPTIONS
  --host ollama|opencode|lmstudio|omp|all
  --transport stdio|http
  --config PATH                Override one host configuration path
  --url URL                    Default: http://127.0.0.1:8765/mcp
  --dry-run                    Print changes without writing
  --remove                     Remove only BelhavenBlade's managed host entry

Set BELHAVENBLADE_TOKEN before binding HTTP outside loopback.
Only test systems you own or are explicitly authorized to assess.
)";
}

bb::Json call_local(bb::BladeServer& server, const std::string& tool, const bb::Json& arguments) {
  auto response = server.handle({{"jsonrpc", "2.0"}, {"id", 1}, {"method", "tools/call"},
      {"params", {{"name", tool}, {"arguments", arguments}}}});
  if (!response) throw bb::BladeError("internal_error", "No local MCP response.");
  if (response->contains("error")) throw bb::BladeError("mcp_error", (*response)["error"].dump());
  const auto result = (*response)["result"];
  if (result.value("isError", false)) {
    const auto text = result["structuredContent"].dump();
    throw bb::BladeError("tool_error", text);
  }
  return result["structuredContent"];
}

}  // namespace

int main(int argc, char** argv) {
  try {
    if (argc < 2) { usage(); return 0; }
    const std::string command = argv[1];
    if (command == "--help" || command == "-h" || command == "help") { usage(); return 0; }
    if (command == "version" || command == "--version") {
      std::cout << "BelhavenBlade " << bb::kVersion << " (MCP " << bb::kProtocolCurrent << " + legacy)\n"; return 0;
    }
    const auto cli = parse(argc, argv, 2);
    if (cli.options.contains("--help")) { usage(); return 0; }

    if (command == "serve") {
      auto options = server_options(cli);
      bb::BladeServer server(options);
      const auto transport = option(cli, "--transport", "stdio");
      if (transport == "stdio") return server.serve_stdio();
      if (transport == "http") return server.serve_http();
      throw bb::BladeError("cli_error", "Transport must be stdio or http.");
    }
    if (command == "doctor") {
      bb::BladeServer server(server_options(cli));
      print(server.doctor(cli.options.contains("--probe-models"))); return 0;
    }
    if (command == "adapters") {
      bb::Registry registry(option(cli, "--adapters", default_adapters().string()));
      print(registry.discover(option(cli, "--query"), option(cli, "--category"), cli.options.contains("--available-only"), 50));
      return 0;
    }
    if (command == "inventory") {
      bb::Registry registry(option(cli, "--adapters", default_adapters().string()));
      print(registry.coverage()); return 0;
    }
    if (command == "run") {
      if (cli.positional.size() != 1 || !cli.options.contains("--scope"))
        throw bb::BladeError("cli_error", "Usage: belhavenblade run ADAPTER --scope SCOPE.json --target HOST [--params JSON]");
      const auto parameters = bb::util::parse_json(option(cli, "--params", "{}"));
      auto options = server_options(cli);
      print(bb::run_adapter_cli(options.adapters, options.data_dir, *options.scope, options.runner,
          cli.positional[0], option(cli, "--target"), parameters, option(cli, "--approval-id")));
      return 0;
    }
    if (command == "approve") {
      if (cli.positional.size() != 1) throw bb::BladeError("cli_error", "Usage: belhavenblade approve APPROVAL_ID [--data-dir PATH]");
      bb::Store store(option(cli, "--data-dir", bb::util::default_data_dir().string()));
      print(store.approve(cli.positional[0])); return 0;
    }
    if (command == "report") {
      bb::BladeServer server(server_options(cli));
      const auto format = option(cli, "--format", "json");
      const auto report = call_local(server, "belhaven_report", {{"format", format}});
      if (cli.options.contains("--output")) {
        const auto output = option(cli, "--output");
        if (format == "json") bb::util::atomic_write(output, report.dump(2) + "\n");
        else bb::util::atomic_write(output, report.at("text").get<std::string>());
        print({{"output", bb::fs::absolute(output).string()}, {"format", format}});
      } else {
        print(report);
      }
      return 0;
    }
    if (command == "workflow") {
      if (!cli.options.contains("--file")) throw bb::BladeError("cli_error", "workflow requires --file WORKFLOW.json");
      const auto workflow = bb::util::parse_json(bb::util::read_file(option(cli, "--file")));
      bb::BladeServer server(server_options(cli));
      print(call_local(server, "belhaven_workflow", workflow)); return 0;
    }
    if (command == "integrate") {
      const auto host = option(cli, "--host");
      if (host.empty()) throw bb::BladeError("cli_error", "integrate requires --host ollama|opencode|lmstudio|omp|all");
      if (host == "all" && cli.options.contains("--config")) throw bb::BladeError("cli_error", "--config requires one explicit host.");
      const auto options = server_options(cli);
      const auto transport = option(cli, "--transport", "stdio");
      const auto url = option(cli, "--url", "http://127.0.0.1:8765/mcp");
      const bool dry = cli.options.contains("--dry-run");
      const bool remove = cli.options.contains("--remove");
      if (host == "all") {
        bb::Json results = bb::Json::array();
        for (const auto& item : {"ollama", "opencode", "lmstudio", "omp"})
          results.push_back(bb::integrate_host(item, transport, std::nullopt, options.scope, options.adapters,
                                               options.data_dir, url, dry, remove));
        print(results);
      } else {
        std::optional<bb::fs::path> config;
        if (cli.options.contains("--config")) config = bb::fs::path(option(cli, "--config"));
        print(bb::integrate_host(host, transport, config, options.scope, options.adapters,
                                 options.data_dir, url, dry, remove));
      }
      return 0;
    }
    throw bb::BladeError("cli_error", "Unknown command: " + command);
  } catch (const bb::BladeError& error) {
    std::cerr << "BelhavenBlade [" << error.code << "]: " << error.what() << '\n'; return 2;
  } catch (const std::exception& error) {
    std::cerr << "BelhavenBlade: " << error.what() << '\n'; return 2;
  }
}
