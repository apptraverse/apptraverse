#include "chat_ui_session.h"
#include <atomic>
#include <cstdlib>
#include <set>
#include <thread>
#include <utility>
#ifndef APPTRAVERSE_CHAT_UI_LOCAL_ONLY
#  include "apptraverse/aether_connection.h"
#endif
#include "apptraverse/application_model_runtime.h"
#include "apptraverse/application_ui_session.h"
#include "apptraverse/distilled_domain_export.h"
#include "apptraverse/embedded_application_model_session.h"
#include "apptraverse/embedded_distilled_domain.h"
#include "apptraverse/noninteractive_crt.h"
#include "apptraverse/object_serialization.h"
#include "apptraverse/overlay_domain_storage.h"
#include "apptraverse/single_file_user_storage.h"
#if !defined(APPTRAVERSE_CHAT_UI_PRODUCER) || defined(APPTRAVERSE_CHAT_UI_DESKTOP_LOAD_ONLY)
#  ifdef _WIN32
#    include "generated/windows/chat_ui_supply.h"
#  elif defined(__APPLE__)
#    include "generated/apple/chat_ui_supply.h"
#  else
#    include "generated/chat_ui_supply.h"
#  endif
#endif
namespace apptraverse::chat::gui {
namespace {
[[noreturn]] void Fail(char const* text) {
  WriteFatalStderr(text);
  std::abort();
}
ChatSession::AdaptersFactory WithDefaultAdapters(ChatSession::AdaptersFactory adapters) {
  if (adapters) return adapters;
#ifdef APPTRAVERSE_CHAT_UI_LOCAL_ONLY
  Fail("SharedNode Chat fixture requires an explicitly supplied local adapter\n");
#else
  return [](std::filesystem::path const& path) {
    return MakeAetherConnectionAdapters(path, "shared-node-chat");
  };
#endif
}
std::set<ae::ObjId> Constants(ae::RamDomainStorage const& backing) {
  std::set<ae::ObjId> result;
  for (auto id : CollectStoredObjectIds(backing))
    if (backing.IsConstantObject(id)) result.insert(id);
  return result;
}
bool SaveLocalRoots(ChatUi& root, std::set<ae::ObjId> const& roots) {
  ae::DomainGraph graph{root.domain,
                        ae::GraphSerializationScope::LocalPersistent};
  graph.force_materialize = true;
  for (auto id : roots) {
    auto object = root.domain->Find(id);
    if (!object || !graph.SaveRoot(object, id).IsOk()) return false;
  }
  return true;
}

bool HasOwnedRoots(ae::RamDomainStorage const& storage,
                   std::set<ae::ObjId> const& roots) {
  auto const ids = CollectStoredObjectIds(storage);
  for (auto id : roots) {
    if (!ids.contains(id)) return false;
  }
  for (auto id : ids) {
    auto const scope = storage.ReadObjectScope(id);
    if (!scope || scope->is_constant || !roots.contains(scope->root_id)) {
      return false;
    }
  }
  return true;
}

bool OpenProfileLayer(ae::RamDomainStorage& storage,
                      std::filesystem::path const& directory,
                      std::set<ae::ObjId> const& roots, bool& exists) {
  std::error_code error;
  exists = std::filesystem::exists(directory / "user.bin", error);
  return !error && (!exists || (LoadUserStorageFile(storage, directory) &&
                               HasOwnedRoots(storage, roots)));
}

bool CapturePortableState(ChatUi& root, ae::RamDomainStorage& storage) {
  SavePersistedObjectGraphToRam(*root.profile_state.preferences, storage);
  // Historical capture can materialize a referenced prefab. Keep its native
  // reference in USER while its immutable layers remain in BACKING.
  std::erase_if(storage.object_scopes, [&](auto const& entry) {
    if (!entry.second.is_constant) return false;
    storage.state.erase(entry.first);
    return true;
  });
  return HasOwnedRoots(storage, {PreferencesId()});
}
}  // namespace
struct Session::Impl {
  Impl(std::filesystem::path path, std::string who, bool role,
       std::string invited, std::function<void()> callback, bool load,
       ChatSession::FlushProfile flush_transport,
       std::filesystem::path transport_profile,
       ChatSession::AdaptersFactory adapters)
      : profile{std::move(path)},
        name{std::move(who)},
        initial_host{std::move(invited)},
        host{role},
        load_only{load},
        changed{std::move(callback)},
        proxy{[this](auto work) { runtime.Post(std::move(work)); }},
        transport{transport_profile.empty() ? profile / "transport"
                                            : std::move(transport_profile),
                  name,
                  [this] {
                    ChatTransportUpdate value{transport.View()};
                    if (last_transport_update == value) return;
                    last_transport_update = value;
                    (void)runtime.TryPost(
                        [value = std::move(value)](ae::Domain& domain) mutable {
                          domain.Find(RootId()).as<ChatUi>()->AcceptTransport(
                              std::move(value));
                        });
                  },
                  {},
                  std::move(flush_transport),
                  WithDefaultAdapters(std::move(adapters))} {}
  std::filesystem::path profile;
  std::string name, initial_host;
  bool host{}, load_only{}, started{};
  std::atomic<bool> stopping{false};
  std::function<void()> changed;
  // Session owns the model Domain. Its controls and command owners keep their
  // canonical identities across room updates and UI journal folds.
  ApplicationModelRuntime runtime{PublicationObjectSource::CanonicalGraph};
  ModelObjectProxy proxy;
  // Owned by the transport callback thread until it joins in Stop().
  std::optional<ChatTransportUpdate> last_transport_update;
  ChatSession transport;
  std::thread worker;
  std::unique_ptr<ApplicationUiSession> ui;
  // Worker-only LOCAL storage and the isolated UI profile path.
  ae::RamDomainStorage* active_local{};
  std::filesystem::path active_profile;
  std::set<ae::ObjId> local_roots;
  std::optional<ui::UiDeviceEnvironment> startup_environment;
  std::optional<std::optional<ui::UiLanguage>> startup_language_preference;
  bool has_user_profile{};

  bool UsesUserProfile(ChatUi const& root) const {
    return has_user_profile || root.profile_state.preferences->language.has_value();
  }

  bool PersistProfile(ChatUi& root) {
    if (!SaveLocalRoots(root, local_roots) ||
        !SaveUserStorageFile(*active_local, active_profile / "local"))
      return false;
    if (!UsesUserProfile(root)) return true;
    ae::RamDomainStorage portable;
    has_user_profile = CapturePortableState(root, portable) &&
                       SaveUserStorageFile(portable, active_profile);
    return has_user_profile;
  }
  void Run() {
    ae::RamDomainStorage user, local, backing;
    active_profile = profile;
#ifdef APPTRAVERSE_CHAT_UI_PRODUCER
    bool const restore = load_only;
    if (!restore) {
      active_profile /= "debug-run-" +
                        std::to_string(ae::ObjId::GenerateUnique().id());
    }
#  ifdef APPTRAVERSE_CHAT_UI_DESKTOP_LOAD_ONLY
    if (restore) {
      InstallEmbeddedDistilledBacking(
          backing, embedded_distilled::shared_chat_ui::kEmbeddedGraph);
    } else {
      BuildUiBacking(backing);
    }
#  else
    BuildUiBacking(backing);
#  endif
#else
    bool const restore = true;
    InstallEmbeddedDistilledBacking(
        backing, embedded_distilled::shared_chat_ui::kEmbeddedGraph);
#endif
    local_roots = CollectClientLocalRoots(backing);
    if (restore) {
      bool has_local_profile{};
      if (!OpenProfileLayer(local, active_profile / "local", local_roots,
                            has_local_profile))
        Fail("cannot load chat S0 LOCAL profile with the current supply\n");
      if (!OpenProfileLayer(user, active_profile, {PreferencesId()}, has_user_profile))
        Fail("cannot load chat S0 USER profile with the current supply\n");
    }
    active_local = &local;
#ifndef __EMSCRIPTEN__
    if (!transport.ConfigureCheckpointsFromEnvironment())
      Fail("Invalid shared node checkpoint interval\n");
#endif
    transport.Start();
    ApplicationModelSessionHooks<ChatUi> hooks;
    hooks.prepare = [this](ChatUi& model) {
      auto root = ChatUi::ptr::MakeFromThis(&model);
      root->BindCompanionSupply();
      root->device_state.Load();
      auto const& factories = PresentationFactories();
      factories.prepare_device(*root->device_state);
      if (startup_environment)
        root->device_state->ObserveEnvironment(*startup_environment,
                                               ui::UiEnvironmentReason::kStartup);
      auto& preferences = *root->profile_state.preferences;
      if (startup_language_preference)
        preferences.SetLanguage(*startup_language_preference);
      root->PrepareLanguage(preferences.language.value_or(
          factories.startup_language.value_or(ui::UiLanguage::kEnglish)));
      root->SetImmediateEventCompaction(true);

      root->create = [this] { transport.CreateRoom(); };
      root->join = [this](std::string invite) {
        transport.JoinRoom(std::move(invite));
      };
      root->send = [this](std::string text, std::uint64_t revision) {
        transport.Send(std::move(text), [this, revision](bool accepted) {
          if (accepted) transport.NotifyPushPeers();
          (void)runtime.TryPost([this, revision, accepted](ae::Domain& model) {
            auto* root = model.Find(RootId()).as<ChatUi>();
            root->CompleteSend(revision, accepted);
          });
        });
      };
      root->Configure(host, name, initial_host);
      root->AcceptTransport(transport.View());
    };
    hooks.persist = [this](ChatUi& root) { return PersistProfile(root) ? 0 : 1; };
    int result = RunClientLocalApplicationModelSession(
        user, local, backing, Constants(backing), RootId(), runtime,
        [this](auto) {
          if (!stopping.load()) changed();
        },
        hooks);
    if (result != 0) Fail("cannot save chat S0 profile\n");
    active_local = nullptr;
  }
};
Session::Session(std::filesystem::path profile, std::string name, bool host,
                 std::string initial_host, std::function<void()> changed,
                 bool load_only, ChatSession::FlushProfile flush_transport,
                 std::filesystem::path transport_profile,
                 ChatSession::AdaptersFactory adapters)
    : impl_{std::make_unique<Impl>(std::move(profile), std::move(name), host,
                                   std::move(initial_host), std::move(changed),
                                   load_only, std::move(flush_transport),
                                   std::move(transport_profile),
                                   std::move(adapters))} {}
Session::~Session() { Stop(); }
void Session::ConfigurePush(std::string uid) {
  impl_->transport.ConfigurePush(std::move(uid));
}
void Session::RegisterPushToken(std::string token, bool apple) {
  impl_->runtime.Post(
      [impl = impl_.get(), token = std::move(token), apple](ae::Domain&) mutable {
        impl->transport.RegisterPushToken(std::move(token), apple);
      });
}
void Session::RegisterWebPush(std::string endpoint) {
  impl_->runtime.Post(
      [impl = impl_.get(), endpoint = std::move(endpoint)](ae::Domain&) mutable {
        impl->transport.RegisterWebPush(std::move(endpoint));
      });
}
void Session::Start() {
  if (impl_->started || impl_->stopping.load()) return;
#if defined(_WIN32)
  if (auto uid = std::getenv("APPTRAVERSE_PUSH_SERVICE_UID"))
    ConfigurePush(uid);
#endif
  impl_->started = true;
  impl_->worker = std::thread{[this] { impl_->Run(); }};
}
void Session::Stop() {
  if (impl_->stopping.exchange(true) || !impl_->started) return;
  // Finish GUI inputs first; then all transport completions can enter the model
  // queue before closing acceptance and draining it for the final LOCAL save.
  impl_->runtime.SyncPost([](ae::Domain&) {});
  impl_->transport.Stop();
  // Close submission and release queued UI snapshots together. The GUI no
  // longer consumes them, but accepted transport completions still drain.
  impl_->runtime.AbandonUnconsumedPublicationsForTeardown();
  impl_->worker.join();
  impl_->ui.reset();
}
void Session::Checkpoint(std::function<void(bool)> completion) {
  auto done =
      std::make_shared<std::function<void(bool)>>(std::move(completion));
  if (impl_->stopping.load() || !impl_->started) {
    (*done)(false);
    return;
  }
  if (!impl_->runtime.TryPost([this, done](ae::Domain& domain) {
        auto* root = domain.Find(RootId()).as<ChatUi>();
        (*done)(impl_->PersistProfile(*root));
      }))
    (*done)(false);
}
bool Session::ApplyPublication(Presentation& host) {
  return ApplyPublication(static_cast<void*>(&host));
}
bool Session::ApplyPublication(void* host, bool mount_initial_presentation) {
  if (impl_->stopping.load()) return false;

  auto bytes = impl_->runtime.TakePublishedCopyForUiApply();
  if (bytes.empty()) return false;
  if (!impl_->ui)
    impl_->ui =
        std::make_unique<ApplicationUiSession>(bytes, host, impl_->proxy,
                                               nullptr, mount_initial_presentation);
  else
    impl_->ui->ApplyStructural(bytes);
  impl_->runtime.NotifyPublicationConsumed();

  return true;
}
void Session::RemountPresentation() {
  if (impl_->ui && !impl_->stopping.load()) impl_->ui->RemountPresentation();
}
bool Session::CaptureUser(std::vector<std::uint8_t>& bytes,
                          std::filesystem::path* output_file) {
  if (!impl_->ui || impl_->stopping.load()) return false;
  bool saved = false;
  impl_->runtime.SyncPost([&](ae::Domain& domain) {
    auto* root = domain.Find(RootId()).as<ChatUi>();
    ae::RamDomainStorage portable;
    saved = CapturePortableState(*root, portable) &&
            SerializeUserStorage(portable, bytes);
    if (saved && output_file) {
      *output_file = impl_->UsesUserProfile(*root)
                         ? impl_->active_profile / "user.bin"
                         : std::filesystem::path{};
    }
  });
  return saved;
}
bool Session::CaptureLocal(std::vector<std::uint8_t>& bytes,
                           std::filesystem::path* output_file) {
  if (!impl_->ui || impl_->stopping.load()) return false;
  bool saved = false;
  impl_->runtime.SyncPost([&](ae::Domain& domain) {
    auto* root = domain.Find(RootId()).as<ChatUi>();
    saved = SaveLocalRoots(*root, impl_->local_roots) &&
            SerializeUserStorage(*impl_->active_local, bytes);
    if (saved && output_file)
      *output_file = impl_->active_profile / "local" / "user.bin";
  });
  return saved;
}
ChatUi const* Session::Mirror() const {
  return impl_->ui ? &static_cast<ChatUi const&>(impl_->ui->root()) : nullptr;
}
ChatView Session::TransportView() const { return impl_->transport.View(); }
ModelObjectProxy& Session::Proxy() { return impl_->proxy; }
void Session::PrepareDeviceEnvironment(ui::UiDeviceEnvironment environment) {
  if (impl_->started) Fail("chat device baseline must precede Start\n");
  impl_->startup_environment = std::move(environment);
}
void Session::SetStartupLanguagePreference(std::optional<ui::UiLanguage> language) {
  if (impl_->started) Fail("chat language preference must precede Start\n");
  impl_->startup_language_preference.emplace(language);
}
}  // namespace apptraverse::chat::gui
