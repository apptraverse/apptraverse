#import "ChatBridge.h"
#include "../chat_ui_session.h"
#include "apptraverse/platform/apple/apple_window_layout.h"
#include "apptraverse/noninteractive_crt.h"
#include <cstdlib>
#include <cerrno>
#include <filesystem>
#include <sys/file.h>
#include <fcntl.h>
#include <unistd.h>
#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#include "apptraverse/platform/macos/macos_application_bridge.h"
#else
#include "apptraverse/platform/ios/ios_application_bridge.h"
#endif
using namespace apptraverse::chat::gui;
static NSString* Text(std::string const& value) {
  NSString* result=[[NSString alloc] initWithBytes:value.data() length:value.size() encoding:NSUTF8StringEncoding];
  if(!result){apptraverse::WriteFatalStderr("invalid chat UI text\n");std::abort();}return result;
}
static std::string Utf8(NSString* value) {
  NSData* bytes = [value dataUsingEncoding:NSUTF8StringEncoding allowLossyConversion:NO];
  if (!bytes) { apptraverse::WriteFatalStderr("cannot encode native chat text\n"); std::abort(); }
  if (bytes.length == 0) return {};
  return {static_cast<char const*>(bytes.bytes), bytes.length};
}
static BOOL StartFailure(char const* operation, std::error_code error) {
  auto message = std::string("chat profile ") + operation + ": " + error.message() + "\n";
  apptraverse::WriteFatalStderr(message.c_str());
  return NO;
}
// These typed links and their order are authored by BuildUi, not reconstructed
// from native view state. The adapter shares the library presenters' input path.
template<class T>
static T& PresenterAs(apptraverse::Presenter::ptr const& value) {
  return static_cast<T&>(*value);
}
template<class T>
static T& RequirePresenter(apptraverse::Presenter::ptr const& value) {
  if (!value || value->GetClassId() != T::kClassId) {
    apptraverse::WriteFatalStderr("invalid required Apple chat presenter\n");
    std::abort();
  }
  return static_cast<T&>(*value);
}
static void ValidatePresentationGraph(ChatUi const& model) {
  using namespace apptraverse::ui;
  constexpr unsigned ids[] = {110, 101, 102, 103, 104, 111, 105, 112, 106, 107, 108, 109};
  bool seen[static_cast<unsigned>(Control::Count)]{};
  auto requireSlot = [&](unsigned role, unsigned id) {
    if (role >= static_cast<unsigned>(Control::Count) || seen[role] || ids[role] != id) {
      apptraverse::WriteFatalStderr("invalid required Apple chat slot\n"); std::abort();
    }
    seen[role] = true;
  };
  if (model.native.presenters.size() != model.native.text.size() + model.native.actions.size() + 1) {
    apptraverse::WriteFatalStderr("invalid required Apple chat composition\n"); std::abort();
  }
  for (unsigned i = 0; i < model.native.text.size(); ++i) {
    auto const& p = RequirePresenter<UiTextControlPresenter>(model.native.presenters.at(i));
    if (!p.control || p.control.id() != model.native.text[i].id()) {
      apptraverse::WriteFatalStderr("invalid required Apple text binding\n"); std::abort();
    }
    requireSlot(model.native.text[i]->role, p.control_id);
  }
  for (unsigned i = 0; i < model.native.actions.size(); ++i) {
    auto const& p = RequirePresenter<UiPushButtonPresenter>(model.native.presenters.at(model.native.text.size() + i));
    if (!p.button || p.button.id() != model.native.actions[i].id()) {
      apptraverse::WriteFatalStderr("invalid required Apple button binding\n"); std::abort();
    }
    requireSlot(model.native.actions[i]->action, p.control_id);
  }
  auto const& p = RequirePresenter<UiListContainerPresenter>(model.native.presenters.back());
  if (!p.container || p.container.id() != model.participants.id()) {
    apptraverse::WriteFatalStderr("invalid required Apple list binding\n"); std::abort();
  }
  requireSlot(static_cast<unsigned>(Control::People), p.control_id);
  for (bool present : seen) if (!present) {
    apptraverse::WriteFatalStderr("missing required Apple chat slot\n"); std::abort();
  }
}
static apptraverse::ui::UiTextControlPresenter& TextPresenter(ChatUi const& model, unsigned id) {
  for (unsigned i = 0; i < model.native.text.size(); ++i) {
    auto& presenter = PresenterAs<apptraverse::ui::UiTextControlPresenter>(model.native.presenters.at(i));
    if (presenter.control_id == id) return presenter;
  }
  apptraverse::WriteFatalStderr("unknown Apple text control\n"); std::abort();
}
static apptraverse::ui::UiPushButtonPresenter& ButtonPresenter(ChatUi const& model, unsigned id) {
  for (unsigned i = 0; i < model.native.actions.size(); ++i) {
    auto& presenter = PresenterAs<apptraverse::ui::UiPushButtonPresenter>(
        model.native.presenters.at(model.native.text.size() + i));
    if (presenter.control_id == id) return presenter;
  }
  apptraverse::WriteFatalStderr("unknown Apple button control\n"); std::abort();
}
static NSDictionary* TextSnapshot(apptraverse::ui::UiTextControlPresenter const& presenter) {
  auto const& control = *presenter.control;
  NSMutableArray* rows = [NSMutableArray arrayWithCapacity:control.rows.size()];
  for (auto const& row : control.rows) [rows addObject:Text(row)];
  return @{ @"id":@(presenter.control_id), @"text":Text(control.text), @"rows":rows,
    @"enabled":@(control.enabled), @"visible":@(control.visible), @"readOnly":@(control.read_only),
    @"revision":@(control.revision), @"accessibleLabel":Text(control.accessible_label) };
}
static apptraverse::ui::UiLayoutNode CompactLayout(apptraverse::ui::UiLayoutNode root) {
  // Local responsive projection of the published composition. Persistent
  // constraints and model geometry remain unchanged; the same solver measures it.
  using apptraverse::ui::UiLayoutFlow;
  auto& top = root.children.at(0);
  auto address = top;
  address.children.erase(address.children.begin());
  top.flow = UiLayoutFlow::kVertical;
  top.children = {top.children.front(), std::move(address)};
  auto& body = root.children.at(1);
  body.flow = UiLayoutFlow::kVertical;
  body.children.at(0).grow = 0;
  body.children.at(1).grow = 1;
  return root;
}

#if TARGET_OS_IOS
@interface ATChatBridge ()
- (void)publishMobileEnvironment;
@end
#endif

@implementation ATChatBridge {
  std::unique_ptr<Session> session;
  NSString* profile;
  void (^changed)(void);
  int lock;
  BOOL stopped,started,validatedPresentation;
#if TARGET_OS_OSX
  std::uint64_t placementRevision;
  bool ownInitialPlacement;
  std::optional<bool> observedMaximized;
  bool modeApplied;
  std::uint64_t modePlacementRevision;
#else
  std::optional<apptraverse::ui::UiDeviceEnvironment> mobileEnvironment;
  std::optional<apptraverse::ui::UiDeviceEnvironment> submittedMobileEnvironment;
  std::optional<apptraverse::ui::UiWindowEnvironment> submittedMobileViewport;
  int mobileWidth, mobileHeight;
#endif
}
- (instancetype)initWithProfile:(NSString*)path name:(NSString*)name host:(BOOL)host initialHost:(NSString*)initialHost loadOnly:(BOOL)loadOnly changed:(void (^)(void))callback {
  if((self=[super init])){
    static bool const configured = [] {
      EnsureUiRegistration();
      auto factories = HeadlessUiFactories();
      NSString* language = [[NSLocale preferredLanguages].firstObject
          componentsSeparatedByString:@"-"].firstObject;
      factories.startup_language = [language isEqualToString:@"ru"]
          ? apptraverse::ui::UiLanguage::kRussian
          : apptraverse::ui::UiLanguage::kEnglish;
      ConfigureUiFactories(std::move(factories));
      return true;
    }();
    (void)configured;
    profile = [path copy];
    changed = [callback copy];
    lock = -1;
    __weak ATChatBridge* weakSelf = self;
    char const* nativePath = path.fileSystemRepresentation;
    if (!nativePath || nativePath[0] == '\0') {
      apptraverse::WriteFatalStderr("cannot resolve chat profile path\n"); std::abort();
    }
    session=std::make_unique<Session>(nativePath,Utf8(name),host,
      Utf8(initialHost),[weakSelf]{dispatch_async(dispatch_get_main_queue(),^{
        ATChatBridge* bridge=weakSelf;
        if(bridge&&!bridge->stopped&&bridge->session->ApplyPublication(static_cast<void*>(nullptr))) {
          if (!bridge->validatedPresentation) {
            ValidatePresentationGraph(*bridge->session->Mirror());
            bridge->validatedPresentation = YES;
          }
#if TARGET_OS_IOS
          [bridge publishMobileEnvironment];
#endif
          bridge->changed();
        }
      });},loadOnly);
  }return self;
}
- (void)registerApplePushToken:(NSString*)token {if(!stopped)session->RegisterPushToken(Utf8(token),true);}
- (BOOL)start {
  if(stopped)return NO;if(started)return YES;
  std::error_code error;std::filesystem::create_directories(profile.fileSystemRepresentation,error);
  if(error)return StartFailure("create directory", error);
  std::filesystem::permissions(profile.fileSystemRepresentation,std::filesystem::perms::owner_all,error);
  if(error)return StartFailure("set permissions", error);
  lock=open([[profile stringByAppendingPathComponent:@".host.lock"] fileSystemRepresentation],O_CREAT|O_RDWR,0600);
  if(lock<0)return StartFailure("open lock", {errno, std::generic_category()});
  if(flock(lock,LOCK_EX|LOCK_NB)!=0){
    std::error_code const reason{errno, std::generic_category()};
    close(lock);lock=-1;return StartFailure("acquire lock", reason);
  }
#if TARGET_OS_OSX
  session->PrepareDeviceEnvironment(apptraverse::ui::macos::ReadMacDeviceEnvironment());
#endif
  started=YES;session->Start();return YES;
}
- (void)stop {if(stopped)return;stopped=YES;session->Stop();if(lock>=0){close(lock);lock=-1;}}
- (void)dealloc {[self stop];}
- (void)checkpoint:(void (^)(BOOL))completion {
  if(stopped){completion(NO);return;}
  session->Checkpoint([completion](bool ok){dispatch_async(dispatch_get_main_queue(),^{completion(ok);});});
}
- (uint64_t)editControl:(uint32_t)controlID text:(NSString*)text {
  if (stopped || !session->Mirror()) return 0;
  auto& presenter = TextPresenter(*session->Mirror(), controlID);
  if (!presenter.control->enabled || presenter.control->read_only) return presenter.pending_edit;
  presenter.QueueEditedFromUi(Utf8(text));
  return presenter.pending_edit;
}
- (void)acceptControl:(uint32_t)controlID {
  if (!stopped && session->Mirror()) TextPresenter(*session->Mirror(), controlID).QueueAcceptFromUi();
}
- (uint32_t)clickControl:(uint32_t)controlID {
  if (stopped || !session->Mirror()) return 0;
  auto& presenter = ButtonPresenter(*session->Mirror(), controlID);
  if (!presenter.button->enabled() || !presenter.button->visible()) return 0;
  presenter.NotifyClickedFromUi();
  return presenter.button->FocusControlAfterClick();
}
- (void)editDraft:(NSString*)text { [self editControl:107 text:text]; }
- (void)editInvite:(NSString*)text { [self editControl:103 text:text]; }
- (void)join { [self clickControl:104]; }
- (void)send { [self clickControl:108]; }
- (void)copyID { [self clickControl:102]; }
- (void)observeTranscript:(NSString*)messageID offset:(uint32_t)offset {
  if (!stopped) session->Proxy().Invoke(RootId(), &ChatUi::ObserveTranscriptScroll,
      TranscriptAnchor{Utf8(messageID), offset});
}
- (void)clipboardResult:(BOOL)ok {if(!stopped)session->Proxy().Invoke(RootId(),&ChatUi::ClipboardResult,static_cast<bool>(ok));}
#if TARGET_OS_OSX
- (void)observeEnvironment {
  auto const* model = session->Mirror();
  if (stopped || !started || !model) return;
  session->Proxy().Invoke(model->device_state.id(),
      &apptraverse::ui::UiDeviceState::ObserveEnvironment,
      apptraverse::ui::macos::ReadMacDeviceEnvironment(),
      apptraverse::ui::UiEnvironmentReason::kSystemNotification);
}
- (void)observeWindow:(id)native commit:(BOOL)commit {
  NSWindow* window = native;
  auto const* model = session->Mirror();
  if (stopped || !model || !window.screen) return;
  bool const normal = !window.isMiniaturized && !window.isZoomed &&
      !(window.styleMask & NSWindowStyleMaskFullScreen);
  if (!model->device_state->PlacementFor(RootId())) {
    if (!normal) return;
    ownInitialPlacement = true;
  }
  // Non-normal rectangles must not replace the normal frame. A system
  // notification records DPI/monitor changes without changing user preference.
  session->Proxy().Invoke(model->device_state.id(),
      &apptraverse::ui::UiDeviceState::ObserveWindow,
      apptraverse::ui::macos::ReadMacWindowEnvironment(window, RootId()),
      commit && normal ? apptraverse::ui::UiEnvironmentReason::kUserWindowChange
                       : apptraverse::ui::UiEnvironmentReason::kSystemNotification);
}
- (BOOL)applyWindowPlacement:(id)native {
  NSWindow* window = native;
  auto const* model = session->Mirror();
  if (stopped || !model) return NO;
  auto const* placement = model->device_state->PlacementFor(RootId());
  if (!placement) return NO;
  if (placement->revision == placementRevision ||
      placement->resolution == apptraverse::ui::UiMonitorResolution::kUnavailable)
    return YES;
  if (ownInitialPlacement && placement->revision == 1) {
    placementRevision = placement->revision;
    return YES;
  }
  bool const preserveZoom = placementRevision != 0 && window.isZoomed;
  if (apptraverse::ui::macos::ApplyMacWindowPlacement(window, *placement, preserveZoom))
    placementRevision = placement->revision;
  return YES;
}
- (BOOL)applyWindowMode:(id)native {
  NSWindow* window = native;
  auto const* model = session->Mirror();
  if (stopped || !model || window.isMiniaturized ||
      (window.styleMask & NSWindowStyleMaskFullScreen)) return NO;
  // Placement's existing YES return means handled, not settled. Never zoom
  // until the published normal rectangle has actually been applied.
  auto const* placement = model->device_state->PlacementFor(RootId());
  if (placement && (placement->resolution == apptraverse::ui::UiMonitorResolution::kUnavailable ||
                    placementRevision != placement->revision)) return NO;
  // This native window is the sole live writer. Boolean equality cannot
  // acknowledge an observation (zoom/unzoom can ABA before publication).
  // Replay only on attach/resume or a newly applied placement epoch.
  if (modeApplied && modePlacementRevision == placementRevision) return YES;
  bool const wanted = observedMaximized.value_or(model->WindowMaximized());
  if (window.isZoomed != wanted) [window zoom:nil];
  bool const applied = window.isZoomed == wanted;
  if (applied) { modeApplied = true; modePlacementRevision = placementRevision; }
  return applied;
}
- (void)observeWindowMode:(id)native {
  NSWindow* window = native;
  auto const* model = session->Mirror();
  if (stopped || !model || window.isMiniaturized || window.inLiveResize ||
      (window.styleMask & NSWindowStyleMaskFullScreen)) return;
  bool const value = window.isZoomed;
  if (value == observedMaximized.value_or(model->WindowMaximized())) return;
  observedMaximized = value;
  session->Proxy().Invoke(RootId(), &ChatUi::ObserveWindowMaximized, value);
}
- (void)resetWindowPlacement { placementRevision = 0; ownInitialPlacement = false; modeApplied = false; }
#else
- (void)observeMobileSettings:(ATIosDeviceSettings)settings {
  if (stopped) return;
  mobileEnvironment = apptraverse::ui::ios::IosDeviceEnvironment(settings);
  if (!started) session->PrepareDeviceEnvironment(*mobileEnvironment);
  else [self publishMobileEnvironment];
}
- (void)reportMobileViewportWidth:(int)width height:(int)height {
  if (stopped || width < 1 || height < 1) return;
  mobileWidth = width; mobileHeight = height;
  [self publishMobileEnvironment];
}
- (void)publishMobileEnvironment {
  auto const* model = session->Mirror();
  if (stopped || !started || !model || !mobileEnvironment) return;
  auto const id = model->device_state.id();
  if (submittedMobileEnvironment != mobileEnvironment) {
    submittedMobileEnvironment = mobileEnvironment;
    session->Proxy().Invoke(id, &apptraverse::ui::UiDeviceState::ObserveEnvironment,
        *mobileEnvironment, apptraverse::ui::UiEnvironmentReason::kSystemNotification);
  }
  if (mobileWidth < 1 || mobileHeight < 1) return;
  auto const dpi = mobileEnvironment->system_dpi_x;
  apptraverse::ui::UiWindowEnvironment viewport{RootId(), {}, dpi, dpi,
      {0, 0, mobileWidth, mobileHeight}};
  if (submittedMobileViewport == viewport) return;
  submittedMobileViewport = viewport;
  session->Proxy().Invoke(id, &apptraverse::ui::UiDeviceState::ObserveWindow,
      viewport, apptraverse::ui::UiEnvironmentReason::kSystemNotification);
}
#endif
- (NSDictionary*)snapshot {
  auto const* model=session->Mirror();if(!model)return @{@"loaded":@NO};
  NSMutableArray* labels=[NSMutableArray array];
  for(unsigned i=0;i<static_cast<unsigned>(Label::Count);++i)[labels addObject:Text(model->Text(static_cast<Label>(i)))];
  auto const& data=model->connection;
  // These acceptance metrics come from the live transport, not the UI graph.
  auto const diagnostics=session->TransportView();
  NSMutableArray* controls = [NSMutableArray arrayWithCapacity:static_cast<unsigned>(Control::Count)];
  for (unsigned i = 0; i < static_cast<unsigned>(Control::Count); ++i) [controls addObject:NSNull.null];
  for (unsigned i = 0; i < model->native.text.size(); ++i) {
    auto const& presenter = PresenterAs<apptraverse::ui::UiTextControlPresenter>(model->native.presenters.at(i));
    controls[model->native.text[i]->role] = TextSnapshot(presenter);
  }
  for (unsigned i = 0; i < model->native.actions.size(); ++i) {
    auto const& presenter = PresenterAs<apptraverse::ui::UiPushButtonPresenter>(
        model->native.presenters.at(model->native.text.size() + i));
    controls[model->native.actions[i]->action] = @{ @"id":@(presenter.control_id),
      @"text":Text(presenter.button->label->Resolve(model->presenter->locale->language_index())),
      @"rows":@[], @"enabled":@(presenter.button->enabled()), @"visible":@(presenter.button->visible()),
      @"readOnly":@YES, @"revision":@0, @"accessibleLabel":@"" };
  }
  auto const& list = PresenterAs<apptraverse::ui::UiListContainerPresenter>(model->native.presenters.back());
  NSMutableArray* people = [NSMutableArray array];
  for (auto const& row : list.container->rows)
    [people addObject:Text(row->primary_text->Resolve(model->presenter->locale->language_index()))];
  controls[static_cast<unsigned>(Control::People)] = @{ @"id":@(list.control_id),
    @"text":@"", @"rows":people, @"enabled":@YES, @"visible":@YES,
    @"readOnly":@YES, @"revision":@0, @"accessibleLabel":Text(model->Text(Label::People)) };
  auto const& root = model->layout_state->EffectiveRoot();
  auto const appearance = model->device_state->appearance;
  NSMutableArray* messageIDs = [NSMutableArray arrayWithCapacity:model->message_ids.size()];
  for (auto const& id : model->message_ids) [messageIDs addObject:Text(id)];
  auto const anchor = model->TranscriptScroll();
  auto const resolved = model->ResolveTranscriptScroll();
  return @{@"loaded":@YES, @"controls":controls,
#if TARGET_OS_OSX
    @"windowMaximized":@(model->WindowMaximized()),
#endif
    @"messageIDs":messageIDs, @"transcriptID":Text(anchor.message_id),
    @"transcriptOffset":@(anchor.text_byte_offset), @"transcriptResolved":@(resolved.has_value()),
    @"transcriptResolvedOffset":@(resolved ? resolved->text_byte_offset : anchor.text_byte_offset),
    @"layout":[[ATAppleWindowLayout alloc] initWithRoot:root],
    @"compactLayout":[[ATAppleWindowLayout alloc] initWithRoot:CompactLayout(root)],
    @"theme":@(static_cast<unsigned>(appearance.theme)), @"softenDark":@(appearance.soften_dark), @"labels":labels, @"title":Text(model->Title()),
    @"width":@(model->client_width()), @"height":@(model->client_height()), @"x":@(model->x()), @"y":@(model->y()),
    @"restoreWidth":@(model->restore_client_width()), @"restoreHeight":@(model->restore_client_height()),
    @"hasExplicitPlacement":@(model->HasExplicitPosition()),
    @"uid":Text(data.uid), @"invite":Text(model->editing.invite),
    @"editRevision":@(model->editing.revision), @"copyRequest":@(model->copy_request),
    @"status":Text(model->Get(Control::Status).text),
    @"ready":@(data.ready), @"in_room":@(data.in_room), @"online":@(data.online), @"host":@(model->editing.host),
    @"tcp":@(diagnostics.tcp_path_verified), @"pending":@(diagnostics.pending_packets),
    @"pending_progress":@(diagnostics.pending_progress_packets),
    @"participants":controls[static_cast<unsigned>(Control::People)][@"rows"],
    @"messages":controls[static_cast<unsigned>(Control::Messages)][@"rows"]};
}
@end
