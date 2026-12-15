#include "belhaven.hpp"

#include <iostream>

using namespace bb;

namespace {
int failures = 0;
void check(bool condition, const std::string& name) {
  if (!condition) { ++failures; std::cerr << "FAIL: " << name << '\n'; }
  else std::cout << "PASS: " << name << '\n';
}

template <typename F>
void throws_code(F&& function, const std::string& code, const std::string& name) {
  try { function(); check(false, name); }
  catch (const BladeError& e) { check(e.code == code, name + " (" + e.code + ")"); }
}
}

int main() {
  check(util::sha256("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "SHA-256 known vector");
  check(util::sha256("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "SHA-256 empty vector");
  check(util::extract_host("HTTPS://Example.COM:443/a", "url") == "example.com", "URL host normalization");
  check(util::is_loopback("127.0.0.1") && util::is_loopback("[::1]"), "Exact IPv4 and IPv6 loopback recognition");
  check(!util::is_loopback("127.attacker.example") && !util::is_loopback("localhost.attacker.example"), "Reject loopback lookalike hosts");
  throws_code([]{ util::extract_host("file:///etc/passwd", "url"); }, "invalid_target", "Reject non-HTTP URL");
  throws_code([]{ util::extract_host("127.0.0.1;id", "host"); }, "invalid_target", "Reject shell metacharacters");

  const auto root = fs::temp_directory_path() / ("belhavenblade-tests-" + util::random_id(""));
  fs::create_directories(root);
  try {
    const auto scope_path = root / "scope.json";
    util::atomic_write(scope_path, R"({
      "schema_version":1,"engagement":"unit-lab",
      "authorization":{"confirmed":true},"allow":["127.0.0.0/8","::1/128",".example.test"],"deny":["127.0.0.9"],
      "limits":{"timeout_seconds":5,"max_output_bytes":65536},"approval":{"risks":["high"]}
    })");
    Scope scope(scope_path);
    scope.validate_target("127.0.0.1", "host");
    scope.validate_target("http://127.0.0.1:8080/a", "url");
    scope.validate_target("sub.example.test", "host");
    scope.validate_target("::1", "host");
    check(true, "Allowed IPv4, IPv6, URL, and wildcard scope");
    throws_code([&]{ scope.validate_target("127.0.0.9", "host"); }, "out_of_scope", "Deny rule wins");
    throws_code([&]{ scope.validate_target("192.0.2.1", "host"); }, "out_of_scope", "Deny by default");
    throws_code([&]{ scope.validate_target("https://example.org", "url"); }, "out_of_scope", "URL outside scope");

    Store store(root / "data");
    const auto artifact = store.put_artifact("Bearer super-secret\nline two\n", "text/plain", "unit");
    const auto duplicate = store.put_artifact("Bearer super-secret\nline two\n", "text/plain", "unit-again");
    check(artifact == duplicate, "Content-addressed artifact deduplication");
    const auto chunk = store.read_artifact(artifact, 0, 4096, true);
    check(chunk["text"].get<std::string>().find("super-secret") == std::string::npos, "Artifact preview redaction");
    const auto raw = store.read_artifact(artifact, 0, 4096, false);
    check(raw["text"].get<std::string>().find("super-secret") != std::string::npos, "Raw evidence remains intact");
    check(store.read_artifact(artifact, 7, 4, false)["text"] == "supe", "Artifact range reads");

    Registry registry(fs::path(BELHAVENBLADE_TEST_ROOT) / "adapters");
    check(registry.size() >= 9, "Load curated adapter manifests");
    check(registry.discover("scope", "", false, 10)["returned"].get<int>() >= 1, "Progressive adapter discovery");
    check(registry.describe("core.scope_check")["input_schema"]["required"][0] == "target", "Describe typed schema");

    Runner runner(registry, scope, store, RunnerOptions{});
    const auto execution = runner.execute("core.scope_check", "127.0.0.1", Json::object(), "", 4, 2000, false);
    check(execution["status"] == "completed", "Built-in scoped execution");
    check(execution.contains("stdout_artifact") && execution.contains("observation_id"), "Execution evidence lineage");
    const auto cached = runner.execute("core.scope_check", "127.0.0.1", Json::object(), "", 4, 2000, true);
    const auto cached_again = runner.execute("core.scope_check", "127.0.0.1", Json::object(), "", 4, 2000, true);
    check(cached_again["cache_hit"] == true, "Short-lived result cache");
    throws_code([&]{ runner.execute("core.scope_check", "192.0.2.1", Json::object(), "", 4, 2000, false); }, "out_of_scope", "Runner blocks out-of-scope target");
    throws_code([&]{ runner.execute("core.scope_check", "127.0.0.1", Json{{"unexpected", true}}, "", 4, 2000, false); }, "invalid_parameters", "Runner rejects unknown parameters");
    const auto approval = runner.execute("web.nuclei", "http://127.0.0.1", Json::object(), "", 4, 2000, false);
    check(approval["status"] == "approval_required", "High-risk execution requires approval");
    const auto approved = store.approve(approval["approval_id"].get<std::string>());
    check(approved["approved"] == true, "Out-of-band approval is recorded");

    const auto unconfirmed = root / "unconfirmed.json";
    util::atomic_write(unconfirmed, R"({"schema_version":1,"engagement":"bad","authorization":{"confirmed":false},"allow":["localhost"]})");
    throws_code([&]{ Scope bad(unconfirmed); }, "authorization_required", "Unconfirmed scope is rejected");
  } catch (const std::exception& e) {
    ++failures; std::cerr << "UNEXPECTED EXCEPTION: " << e.what() << '\n';
  }
  fs::remove_all(root);
  if (failures) { std::cerr << failures << " test(s) failed\n"; return 1; }
  std::cout << "All unit tests passed\n";
  return 0;
}
