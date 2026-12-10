#include "client.h"
#include <random>

namespace note {
using Clock = std::chrono::steady_clock;
Connection::Connection(fs::path const& path, std::string endpoint, std::string registration_parent_uid)
    : peer_{path, "simplenote", true, std::move(registration_parent_uid)}, endpoint_{std::move(endpoint)} {
  std::random_device random;
  request_ = (std::uint64_t{random()} << 32) | random();
  peer_.Receive([this](std::string const& source, Frame frame) {
    if (!callback_ || source != endpoint_ || frame.protocol != protocol ||
        frame.request != pending_.request || (frame.kind != Reply && frame.kind != Error)) return;
    auto done = std::exchange(callback_, {});
    done(frame.kind == Reply, std::move(frame.payload));
  });
}
void Connection::Call(unsigned command, Bytes data, Handler callback) {
  if (Busy()) return;
  pending_ = {protocol, command, "", 0, std::move(data), ++request_};
  callback_ = std::move(callback);
  retry_ = {};
  auto opening = command == Register || command == Login || peer_.Endpoint().empty();
  expires_ = Clock::now() + ((opening || command == PublishChunk) ?
      std::chrono::seconds{120} : std::chrono::seconds{45});
}
void Connection::Tick() {
  peer_.Tick();
  if (!callback_) return;
  auto now = Clock::now();
  if (now >= expires_) {
    auto done = std::exchange(callback_, {});
    Writer error;
    error.Text("Offline. Changes saved on this device.");
    done(false, std::move(error.bytes));
  } else if (now >= retry_) {
    peer_.Send(endpoint_, pending_);
    retry_ = now + (pending_.kind == PublishChunk ?
        std::chrono::seconds{15} : std::chrono::seconds{2});
  }
}
Editor::Editor(fs::path path, std::string endpoint, std::string app,
               std::string platform, std::string version)
    : path_{std::move(path)}, lock_{path_ / "editor.lock"}, app_{std::move(app)},
      platform_{std::move(platform)}, version_{std::move(version)} {
  if (!lock_.acquired()) { durable_ = false; status_ = "Document already open"; return; }
  connection_.emplace(path_ / "aether", std::move(endpoint));
  Bytes bytes;
  if (!fs::exists(path_ / "document.bin")) return;
  if (!update_lab::ReadFile(path_ / "document.bin", bytes, 4 * text_limit)) {
    durable_ = false; status_ = "Cannot read local document"; return;
  }
  Reader state{bytes};
  auto schema = state.Number();
  token_ = state.Text(128);
  email_ = state.Text(254);
  base_ = state.Text(text_limit);
  text_ = state.Text(text_limit);
  pending_ = state.Text(text_limit);
  revision_ = state.Number();
  sequence_ = state.Number();
  has_pending_ = state.Number() != 0;
  if (!state.Done() || schema != 1) {
    status_ = "Unsupported local document";
    durable_ = false;
  } else if (SignedIn()) status_ = "Saved locally";
}
bool Editor::Save() {
  Writer state;
  state.Number(1);
  state.Text(token_); state.Text(email_); state.Text(base_); state.Text(text_); state.Text(pending_);
  state.Number(revision_); state.Number(sequence_); state.Number(has_pending_);
  if (update_lab::AtomicWrite(path_ / "document.bin", state.bytes)) return true;
  status_ = "Cannot save local document";
  durable_ = false;
  return false;
}
bool Editor::Edit(std::string text) {
  if (!durable_ || text.size() > text_limit || !Utf8(text)) return false;
  if (text == text_) return true;
  status_ = "Saved locally";
  text_ = std::move(text);
  next_ = Clock::now() + std::chrono::milliseconds{450};
  return Save();
}
void Editor::Authenticate(bool register_account, std::string_view email, std::string_view password) {
  if (!durable_ || connection_->Busy() || email.size() > 254 || password.size() > 256) return;
  std::string address{email};
  for (char& ch : address) if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
  if (!email_.empty() && email_ != address) {
    status_ = "Sign in with the account already used on this device.";
    return;
  }
  Writer request;
  request.Text(app_); request.Text(address); request.Text(password);
  status_ = "Connecting…";
  connection_->Call(register_account ? Register : Login, std::move(request.bytes),
      [this, address = std::move(address)](bool ok, Bytes data) {
    Reader reply{data};
    if (!ok) { status_ = reply.Text(512); return; }
    auto token = reply.Text(128);
    if (!reply.Done() || token.empty()) { status_ = "Invalid sign-in reply"; return; }
    email_ = address;
    token_ = std::move(token);
    needs_login_ = false;
    Save();
    next_ = {};
  });
}
void Editor::Synchronize() {
  if (!has_pending_ && text_ != base_) {
    has_pending_ = true;
    pending_ = text_;
    ++sequence_;
    if (!Save()) return;
  }
  Writer request;
  request.Text(app_); request.Text(token_);
  request.Number(revision_);
  request.Number(has_pending_ ? sequence_ : 0);
  request.Text(has_pending_ ? base_ : std::string{});
  request.Text(pending_);
  connection_->Call(Sync, std::move(request.bytes), [this](bool ok, Bytes data) {
    Reader reply{data};
    if (!ok) {
      status_ = reply.Text(512);
      needs_login_ = status_ == "Sign in required";
      return;
    }
    auto snapshot = reply.Blob(96 * 1024);
    DocumentValue remote;
    if (!reply.Done() || !DecodeDocument(snapshot, remote) || remote.revision < revision_) {
      status_ = "Invalid Shared Node reply"; return;
    }
    auto merged = Merge(has_pending_ ? pending_ : base_, text_, remote.text);
    if (merged.size() > text_limit) { status_ = "Combined document exceeds limit"; return; }
    revision_ = remote.revision;
    base_ = std::move(remote.text);
    text_ = std::move(merged);
    pending_.clear();
    has_pending_ = false;
    if (Save()) status_ = "Synced";
  });
}
void Editor::Tick() {
  if (!durable_) return;
  connection_->Tick();
  if (!SignedIn() || needs_login_ || connection_->Busy() || Clock::now() < next_) return;
  next_ = Clock::now() + std::chrono::seconds{2};
  if (!recorded_) {
    Writer request;
    request.Text(app_); request.Text(token_); request.Text(platform_); request.Text(version_);
    connection_->Call(RecordInstall, std::move(request.bytes), [this](bool ok, Bytes data) {
      recorded_ = true;
      if (!ok) {
        Reader reply{data};
        if (reply.Text(512) == "Sign in required") needs_login_ = true;
      }
    });
    return;
  }
  Synchronize();
}
}
