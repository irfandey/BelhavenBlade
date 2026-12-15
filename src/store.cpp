#include "belhaven.hpp"

#include <fstream>
#include <regex>

namespace bb {

Store::Store(fs::path data_dir)
    : data_dir_(fs::absolute(std::move(data_dir))),
      state_path_(data_dir_ / "state.json"),
      artifacts_dir_(data_dir_ / "artifacts") {
  std::error_code ec;
  fs::create_directories(artifacts_dir_, ec);
  if (ec) throw BladeError("io_error", "Cannot create data directory: " + data_dir_.string());
  if (fs::exists(state_path_)) {
    state_ = util::parse_json(util::read_file(state_path_, 128 * 1024 * 1024));
    if (state_.value("schema_version", 0) != 1)
      throw BladeError("state_error", "Unsupported state schema; back up the data directory before upgrading.");
  } else {
    state_ = {{"schema_version", 1}, {"created_at", util::utc_now()},
              {"assets", Json::object()}, {"observations", Json::object()},
              {"findings", Json::object()}, {"executions", Json::object()},
              {"approvals", Json::object()}, {"artifacts", Json::object()},
              {"metrics", {{"executions", 0}, {"cache_hits", 0}, {"denied_executions", 0},
                            {"raw_bytes", 0}, {"model_facing_bytes", 0}, {"observations_deduplicated", 0}}}};
    save_locked();
  }
}

Json Store::snapshot() const {
  std::lock_guard lock(mutex_);
  return state_;
}

void Store::transaction(const std::function<void(Json&)>& mutation) {
  std::lock_guard lock(mutex_);
  Json previous = state_;
  try {
    mutation(state_);
    state_["updated_at"] = util::utc_now();
    save_locked();
  } catch (...) {
    state_ = std::move(previous);
    throw;
  }
}

void Store::save_locked() const {
  util::atomic_write(state_path_, state_.dump(2) + "\n");
}

void Store::audit(const std::string& event, const Json& details) {
  std::lock_guard lock(mutex_);
  const Json entry = {{"timestamp", util::utc_now()}, {"event", event}, {"details", details}};
  std::ofstream out(data_dir_ / "audit.jsonl", std::ios::binary | std::ios::app);
  if (!out) throw BladeError("io_error", "Cannot append the audit log.");
  out << entry.dump() << '\n';
  out.flush();
  if (!out) throw BladeError("io_error", "Cannot flush the audit log.");
}

std::string Store::put_artifact(const std::string& bytes, const std::string& media_type,
                                const std::string& lineage) {
  const auto hash = util::sha256(bytes);
  const auto relative = fs::path(hash.substr(0, 2)) / hash;
  const auto destination = artifacts_dir_ / relative;
  if (!fs::exists(destination)) util::atomic_write(destination, bytes);
  transaction([&](Json& state) {
    if (!state["artifacts"].contains(hash)) {
      state["artifacts"][hash] = {{"sha256", hash}, {"bytes", bytes.size()},
          {"media_type", media_type}, {"created_at", util::utc_now()}, {"lineage", lineage},
          {"path", relative.generic_string()}};
    }
  });
  return hash;
}

Json Store::read_artifact(const std::string& id, std::size_t offset, std::size_t max_bytes,
                          bool redact_output) const {
  if (!std::regex_match(id, std::regex("[0-9a-f]{64}")))
    throw BladeError("invalid_artifact", "Artifact IDs are 64-character SHA-256 hashes.");
  Json metadata;
  {
    std::lock_guard lock(mutex_);
    if (!state_["artifacts"].contains(id)) throw BladeError("not_found", "Unknown artifact: " + id);
    metadata = state_["artifacts"][id];
  }
  const auto bytes = util::read_file(artifacts_dir_ / metadata["path"].get<std::string>(), 64 * 1024 * 1024);
  if (util::sha256(bytes) != id) throw BladeError("integrity_error", "Artifact hash verification failed: " + id);
  if (offset > bytes.size()) throw BladeError("invalid_offset", "Artifact offset exceeds its size.");
  max_bytes = std::max<std::size_t>(1, std::min<std::size_t>(max_bytes, 1024 * 1024));
  const auto end = std::min(bytes.size(), offset + max_bytes);
  auto text = bytes.substr(offset, end - offset);
  if (redact_output) text = util::redact(text);
  return {{"artifact_id", id}, {"sha256", id}, {"offset", offset}, {"next_offset", end},
          {"total_bytes", bytes.size()}, {"has_more", end < bytes.size()},
          {"redacted", redact_output}, {"media_type", metadata["media_type"]},
          {"text", text}};
}

Json Store::approve(const std::string& approval_id) {
  transaction([&](Json& state) {
    if (!state["approvals"].contains(approval_id))
      throw BladeError("not_found", "Unknown approval ID: " + approval_id);
    state["approvals"][approval_id]["approved"] = true;
    state["approvals"][approval_id]["approved_at"] = util::utc_now();
  });
  audit("approval.granted", {{"approval_id", approval_id}});
  Json snapshot;
  {
    std::lock_guard lock(mutex_);
    snapshot = state_["approvals"][approval_id];
  }
  return snapshot;
}

Json Store::status() const {
  std::lock_guard lock(mutex_);
  return {{"data_dir", data_dir_.string()}, {"assets", state_["assets"].size()},
          {"observations", state_["observations"].size()}, {"findings", state_["findings"].size()},
          {"executions", state_["executions"].size()}, {"artifacts", state_["artifacts"].size()},
          {"metrics", state_["metrics"]}};
}

}  // namespace bb
