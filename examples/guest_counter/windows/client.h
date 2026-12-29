#pragma once
#include "room.h"
#include "apptraverse/application_model_runtime.h"
#include <future>

namespace guest_counter {
class Client final : public IByteLink {
 public:
  Client(ApplicationModelRuntime& runtime, Application& app, ae::RamDomainStorage& backing,
         std::unique_ptr<IConnectionTransport> transport, std::string service,
         std::function<bool()> persist,
         std::function<bool(std::string_view)> send_control = {});
  ~Client() override;
  void SetReceiver(Receiver callback) override { receiver_ = std::move(callback); }
  bool Send(std::string const& to, Bytes const& bytes) override;
  LinkAvailability Availability(std::string const& endpoint) const override;
  void Tick();

 private:
  void Request(Command command, std::string address);
  void Queue(std::string request);
  void QueueLeave();
  void SendControl(std::string const& request);
  void Receive(std::string const& from, Bytes const& data);
  void ConnectRoom(std::string const& host, ae::ObjId id, bool restore);
  void BindLocal();
#if GUEST_COUNTER_ACCOUNTS
  void Login();
#endif
  ApplicationModelRuntime& runtime_;
  Application& app_;
  ae::RamDomainStorage& backing_;
  std::string service_, request_, uid_;
  std::function<bool()> persist_;
  std::function<bool(std::string_view)> send_control_;
  std::unique_ptr<IConnectionTransport> link_;
  Receiver receiver_;
  std::unique_ptr<SharedSyncRuntime> sync_;
  std::uint64_t next_progress_{}, retry_{}, deadline_{}, offer_expires_{};
  std::string leave_address_;
  std::uint64_t leave_intent_{};
  bool bound_{};
#if GUEST_COUNTER_ACCOUNTS
  std::stop_source login_stop_;
  std::future<std::string> login_;
#endif
};
}
