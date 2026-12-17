#import "EditorBridge.h"
#import <TargetConditionals.h>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#include <algorithm>
#include <optional>
#include <cstdio>
#include <mutex>
#include <set>
#include "editor_ui_session.h"
#include "editor_supply_presenters.h"
#include "apptraverse/ui/ui_constraint_layout.h"
#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#include "apptraverse/platform/macos/macos_application_bridge.h"
#else
#import <UIKit/UIKit.h>
#include "EditorGoogle.h"
#include "apptraverse/platform/ios/ios_application_bridge.h"
#endif
namespace gui=apptraverse::example::shared_editor::gui;
namespace ui=apptraverse::ui;
static void StartupStage(char const* token){static std::mutex lock;static std::set<std::string> emitted;std::lock_guard guard{lock};if(!emitted.insert(token).second)return;std::fprintf(stderr,"EditorStartup %s\n",token);std::fflush(stderr);}
static NSString* Text(std::string const& value){
  auto result=[[NSString alloc]initWithBytes:value.data() length:value.size() encoding:NSUTF8StringEncoding];
  if(!result)std::abort();return result;
}
static std::string Utf8(NSString* value){
  auto data=[value dataUsingEncoding:NSUTF8StringEncoding allowLossyConversion:NO];
  if(!data)std::abort();if(!data.length)return {};return {static_cast<char const*>(data.bytes),data.length};
}
#if !TARGET_OS_OSX
static ui::UiDeviceEnvironment InitialMobileEnvironment(){
  auto traits=UITraitCollection.currentTraitCollection;
  ATIosDeviceSettings settings{UIScreen.mainScreen.scale,
    [UIFont preferredFontForTextStyle:UIFontTextStyleBody].pointSize/17.0,
    traits.userInterfaceStyle==UIUserInterfaceStyleDark,
    traits.accessibilityContrast==UIAccessibilityContrastHigh,
    UIAccessibilityIsReduceMotionEnabled(),UIAccessibilityIsVoiceOverRunning()};
  return ui::ios::IosDeviceEnvironment(settings);
}
#endif
@implementation ATEditorBridge {
  std::unique_ptr<gui::Session> session;
  NSString* profile;
  void(^changed)(void);
  int lock;
  BOOL started,stopped;
  NSString* capturePath;
#if TARGET_OS_OSX
  __weak NSWindow* nativeWindow;
  NSMutableArray* observers;
  id mouseMonitor;
  uint64_t placementRevision;
  BOOL applyingPlacement,ownInitialPlacement,bootstrapApplied;
#else
  ui::UiDeviceEnvironment mobileEnvironment;
  std::optional<ui::UiDeviceEnvironment> submittedEnvironment;
  std::optional<ui::UiWindowEnvironment> submittedViewport;
  int mobileWidth,mobileHeight;
#endif
}
- (instancetype)initWithProfile:(NSString*)path name:(NSString*)name host:(BOOL)host invite:(NSString*)invite changed:(void (^)(void))callback {
  if((self=[super init])){
    gui::EnsureUiRegistration();
#if TARGET_OS_OSX
    auto environment=ui::macos::ReadMacDeviceEnvironment();
#else
    auto environment=InitialMobileEnvironment();mobileEnvironment=environment;
#endif
    gui::ConfigurePortableFactories([environment](ui::UiDeviceState& device){device.ObserveEnvironment(environment,ui::UiEnvironmentReason::kStartup);});
    profile=[path copy];changed=[callback copy];lock=-1;
    __weak ATEditorBridge* weakSelf=self;
    session=std::make_unique<gui::Session>(path.fileSystemRepresentation,Utf8(name),host,Utf8(invite),[weakSelf]{
      StartupStage("publication-wake");
      dispatch_async(dispatch_get_main_queue(),^{
        ATEditorBridge* bridge=weakSelf;
        if(bridge&&!bridge->stopped&&bridge->session->ApplyPublication(nullptr)){
          StartupStage("mirror-applied");
#if TARGET_OS_OSX
          [bridge applyNativePlacement];
#else
          [bridge publishMobileEnvironment];
#endif
          bridge->changed();
          if(bridge->capturePath){
            NSError* error=nil;NSData* data=[NSJSONSerialization dataWithJSONObject:[bridge snapshot] options:NSJSONWritingPrettyPrinted error:&error];
            if(!data||![data writeToFile:bridge->capturePath options:NSDataWritingAtomic error:&error])StartupStage("capture-write-failed");
            else StartupStage("capture-written");
          }
        }
      });
    });
    session->SetExecutableRevision(APPTRAVERSE_EDITOR_EXECUTABLE_VERSION);
#if !TARGET_OS_OSX
    session->ConfigureGoogle(apptraverse::example::shared_editor::MakeIosGoogleOptions());
#endif
    StartupStage("bridge-initialized");
  }return self;
}
- (BOOL)start {
  StartupStage("bridge-start-entered");
  if(stopped)return NO;if(started)return YES;
  std::error_code error;std::filesystem::create_directories(profile.fileSystemRepresentation,error);if(error){StartupStage("profile-directory-failed");return NO;}
  auto file=[profile stringByAppendingPathComponent:@".editor.lock"];
  lock=open(file.fileSystemRepresentation,O_CREAT|O_RDWR,0600);
  if(lock<0){StartupStage("profile-lock-open-failed");return NO;}if(flock(lock,LOCK_EX|LOCK_NB)){close(lock);lock=-1;StartupStage("profile-lock-busy");return NO;}
  started=YES;StartupStage("bridge-starting");session->Start();StartupStage("session-start-requested");return YES;
}
- (void)configureAccounts:(NSString*)service {if(service.length)session->ConfigureAccounts(Utf8(service));}
- (void)configureMailbox:(NSString*)service {if(service.length)session->ConfigureMailbox(Utf8(service));}
- (void)configurePush:(NSString*)service {if(service.length)session->ConfigurePush(Utf8(service));}
- (void)registerApplePushToken:(NSString*)address {if(!stopped)session->UpdatePushToken("apns",Utf8(address));}
- (void)configureGooglePython:(NSString*)python helper:(NSString*)helper {
#if TARGET_OS_OSX
  if(!started)session->ConfigureGoogle({{},Utf8(python),Utf8(helper)});
#endif
}
- (void)setCapturePath:(NSString*)path {if(!started)capturePath=[path copy];}
- (void)configureUpdatesWithInstallation:(NSString*)installation store:(NSString*)store provider:(NSString*)provider {
  if(!started&&(installation.length||store.length||provider.length))session->ConfigureUpdates({profile.fileSystemRepresentation,installation.fileSystemRepresentation,store.fileSystemRepresentation,Utf8(provider),APPTRAVERSE_EDITOR_EXECUTABLE_VERSION});
}
- (void)stop {if(stopped)return;stopped=YES;
#if TARGET_OS_OSX
  for(id token in observers)[NSNotificationCenter.defaultCenter removeObserver:token];
  if(mouseMonitor){[NSEvent removeMonitor:mouseMonitor];mouseMonitor=nil;}
  [observers removeAllObjects];nativeWindow=nil;
#endif
  session->Stop();if(lock>=0){close(lock);lock=-1;}}
- (void)dealloc {[self stop];}
- (void)checkpoint:(void (^)(BOOL))completion {
  if(stopped){completion(NO);return;}
  session->Checkpoint([completion](bool ok){dispatch_async(dispatch_get_main_queue(),^{completion(ok);});});
}
- (void)edit:(NSString*)text revision:(uint64_t)revision sequence:(uint64_t)sequence {
  if(!stopped)session->Proxy().Invoke(gui::RootId(),&gui::EditorUi::ReplaceText,revision,Utf8(text),sequence);
}
- (void)selection:(uint64_t)start end:(uint64_t)end revision:(uint64_t)revision {
  if(!stopped)session->Proxy().Invoke(gui::RootId(),&gui::EditorUi::MoveCaret,revision,start,end);
}
- (void)editInvite:(NSString*)text {if(!stopped)session->Proxy().Invoke(gui::RootId(),&gui::EditorUi::EditInvite,Utf8(text));}
- (void)editAccount:(NSString*)text {if(!stopped)session->Proxy().Invoke(gui::RootId(),&gui::EditorUi::EditAccount,Utf8(text));}
- (void)editPrefabLabel:(NSString*)text {if(!stopped)session->Proxy().Invoke(gui::RootId(),&gui::EditorUi::EditPrefabLabel,Utf8(text));}
- (void)submitCredentials:(unsigned)mode password:(NSString*)password {if(!stopped)session->Proxy().Invoke(gui::RootId(),&gui::EditorUi::SubmitCredentials,mode,Utf8(password));}
- (void)editUpdateInput:(unsigned)role text:(NSString*)text {if(!stopped)session->Proxy().Invoke(gui::RootId(),&gui::EditorUi::EditUpdateInput,role,Utf8(text));}
- (void)selectChoice:(unsigned)role value:(NSString*)value {
  if(stopped)return;auto* root=session->Mirror();auto choice=std::find_if(root->choices.begin(),root->choices.end(),[&](auto const& item){return item->role==role;});
  if(choice==root->choices.end())std::abort();auto selected=std::find((*choice)->values.begin(),(*choice)->values.end(),Utf8(value));
  if(selected==(*choice)->values.end())return;auto row=(*choice)->rows.at(static_cast<std::size_t>(selected-(*choice)->values.begin())).id();
  session->Proxy().Invoke((*choice).id(),&ui::UiListContainer::SubmitListRowSelectionChangedById,row);
}
- (void)submitPrivateJoin:(NSString*)invitation {if(!stopped)session->Proxy().Invoke(gui::RootId(),&gui::EditorUi::SubmitPrivateJoin,Utf8(invitation));}
- (void)copyPrivateInvitation {
  if(stopped)return;auto value=session->PrivateInvitation();BOOL copied=!value.empty();
  if(copied){
#if TARGET_OS_OSX
    [NSPasteboard.generalPasteboard clearContents];copied=[NSPasteboard.generalPasteboard setString:Text(value) forType:NSPasteboardTypeString];
#else
    UIPasteboard.generalPasteboard.string=Text(value);
#endif
  }
  session->Proxy().Invoke(gui::RootId(),&gui::EditorUi::ClipboardResult,static_cast<bool>(copied));
}
- (void)action:(unsigned)action {
  if(stopped)return;
  if(action==gui::kGoogleLogin){
    if(auto* model=session->Mirror())
      session->Proxy().Invoke(gui::RootId(),&gui::EditorUi::SubmitGoogle,model->view.signed_in);
    return;
  }
  session->Proxy().Invoke(gui::RootId(),&gui::EditorUi::Action,action);
}
#if TARGET_OS_OSX
- (void)observeEnvironment {
  auto* model=session->Mirror();if(stopped||!started||!model)return;
  session->Proxy().Invoke(model->device_state.id(),&ui::UiDeviceState::ObserveEnvironment,
    ui::macos::ReadMacDeviceEnvironment(),ui::UiEnvironmentReason::kSystemNotification);
}
- (void)observeNativeWindow:(BOOL)commit {
  auto* model=session->Mirror();auto* window=nativeWindow;
  if(stopped||!model||!window.screen||applyingPlacement)return;
  bool normal=!window.isMiniaturized&&!window.isZoomed&&!(window.styleMask&NSWindowStyleMaskFullScreen);
  if(!model->device_state->PlacementFor(gui::RootId())){if(!normal)return;ownInitialPlacement=YES;}
  session->Proxy().Invoke(model->device_state.id(),&ui::UiDeviceState::ObserveWindow,
    ui::macos::ReadMacWindowEnvironment(window,gui::RootId()),
    commit&&normal?ui::UiEnvironmentReason::kUserWindowChange:ui::UiEnvironmentReason::kSystemNotification);
}
- (void)applyNativePlacement {
  auto* model=session->Mirror();auto* window=nativeWindow;
  if(stopped||!model||!window.screen||window.inLiveResize||applyingPlacement)return;
  auto* placement=model->device_state->PlacementFor(gui::RootId());
  if(!placement&&!bootstrapApplied){
    applyingPlacement=YES;
    [window setContentSize:NSMakeSize(model->restore_client_width(),model->restore_client_height())];
    bootstrapApplied=YES;applyingPlacement=NO;
  }
  if(placement&&placement->revision!=placementRevision&&placement->resolution!=ui::UiMonitorResolution::kUnavailable){
    applyingPlacement=YES;
    if(ownInitialPlacement&&placement->revision==1)placementRevision=placement->revision;
    else if(ui::macos::ApplyMacWindowPlacement(window,*placement,placementRevision!=0&&window.isZoomed))placementRevision=placement->revision;
    applyingPlacement=NO;
  }
  [self observeNativeWindow:NO];
}
- (void)attachWindow:(id)value {
  NSWindow* window=value;if(stopped||nativeWindow==window)return;
  for(id token in observers)[NSNotificationCenter.defaultCenter removeObserver:token];
  if(mouseMonitor){[NSEvent removeMonitor:mouseMonitor];mouseMonitor=nil;}
  observers=[NSMutableArray array];nativeWindow=window;placementRevision=0;ownInitialPlacement=NO;bootstrapApplied=NO;
  if(!window)return;__weak ATEditorBridge* weakSelf=self;
  mouseMonitor=[NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskLeftMouseUp handler:^NSEvent*(NSEvent* event){
    auto* bridge=weakSelf;
    if(bridge&&event.window==bridge->nativeWindow)dispatch_async(dispatch_get_main_queue(),^{[weakSelf observeNativeWindow:YES];});
    return event;
  }];
  for(NSNotificationName name in @[NSWindowDidMoveNotification,NSWindowDidResizeNotification,
      NSWindowDidEndLiveResizeNotification,NSWindowDidChangeScreenNotification,NSWindowDidChangeBackingPropertiesNotification]){
    [observers addObject:[NSNotificationCenter.defaultCenter addObserverForName:name object:window queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification* note){
      auto* bridge=weakSelf;if(!bridge)return;
      [bridge observeEnvironment];
      BOOL commit=[note.name isEqualToString:NSWindowDidEndLiveResizeNotification]||
        ([note.name isEqualToString:NSWindowDidMoveNotification]&&NSEvent.pressedMouseButtons==0);
      [bridge observeNativeWindow:commit];
    }]];
  }
  for(NSNotificationName name in @[NSApplicationDidChangeScreenParametersNotification,NSApplicationDidBecomeActiveNotification]){
    [observers addObject:[NSNotificationCenter.defaultCenter addObserverForName:name object:nil queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification*){[weakSelf observeEnvironment];}]];
  }
  [self observeEnvironment];[self applyNativePlacement];
}
#else
- (void)observeMobileSettings:(ATIosDeviceSettings)settings {
  if(stopped)return;mobileEnvironment=ui::ios::IosDeviceEnvironment(settings);[self publishMobileEnvironment];
}
- (void)reportMobileViewportWidth:(int)width height:(int)height {
  if(stopped||width<1||height<1)return;mobileWidth=width;mobileHeight=height;[self publishMobileEnvironment];
}
- (void)publishMobileEnvironment {
  auto* model=session->Mirror();if(stopped||!started||!model)return;
  auto id=model->device_state.id();
  if(submittedEnvironment!=mobileEnvironment){submittedEnvironment=mobileEnvironment;
    session->Proxy().Invoke(id,&ui::UiDeviceState::ObserveEnvironment,mobileEnvironment,ui::UiEnvironmentReason::kSystemNotification);}
  if(mobileWidth<1||mobileHeight<1)return;auto dpi=mobileEnvironment.system_dpi_x;
  ui::UiWindowEnvironment viewport{gui::RootId(),{},dpi,dpi,{0,0,mobileWidth,mobileHeight}};
  if(submittedViewport==viewport)return;submittedViewport=viewport;
  session->Proxy().Invoke(id,&ui::UiDeviceState::ObserveWindow,viewport,ui::UiEnvironmentReason::kSystemNotification);
}
#endif
- (NSDictionary*)snapshot {
  auto* root=session->Mirror();if(!root)return @{@"loaded":@NO};
  NSMutableArray* carets=[NSMutableArray array];
  NSMutableDictionary* labels=[NSMutableDictionary dictionary];
  NSMutableDictionary* controls=[NSMutableDictionary dictionary];
  NSMutableDictionary* buttons=[NSMutableDictionary dictionary];
  NSMutableDictionary* choices=[NSMutableDictionary dictionary];
  for(auto const& button:root->buttons)labels[@(button->action).stringValue]=Text(button->label->Resolve(0));
  for(auto const& button:root->buttons)buttons[@(button->action).stringValue]=@{@"enabled":@(button->enabled()),@"visible":@(button->visible())};
  for(auto const& control:root->texts)controls[@(control->role).stringValue]=@{@"text":Text(control->text),@"accessible":Text(control->accessible_label),@"visible":@(control->visible),@"enabled":@(control->enabled)};
  for(auto const& choice:root->choices){
    NSMutableArray* rows=[NSMutableArray array];for(std::size_t i=0;i<choice->values.size();++i)[rows addObject:@{@"value":Text(choice->values[i]),@"label":Text(ui::ResolvePresentedListRowPrimaryText(choice->rows.at(i),0))}];
    choices[@(choice->role).stringValue]=@{@"label":Text(choice->label->Resolve(0)),@"rows":rows};
  }
  NSString* logo=@"";
  if(root->logo->active){auto const& png=root->logo->control->image->png;logo=[[NSData dataWithBytes:png.data() length:png.size()]base64EncodedStringWithOptions:0];}
  for(auto const& peer:root->view.carets){
    if(peer.uid==root->view.local_uid)continue;
    [carets addObject:@{@"uid":Text(peer.uid),@"name":Text(peer.name),@"start":@(peer.start),@"end":@(peer.end)}];
  }
  return @{@"loaded":@YES,@"text":Text(root->view.text),@"uid":Text(root->view.local_uid),
    @"status":Text(root->view.status+" | "+root->view.account_status),@"invite":Text(root->invite),@"revision":@(root->view.revision),
    @"sequence":@(root->view.edit_sequence),@"ready":@(root->view.ready),@"inRoom":@(root->view.in_room),
    @"canUndo":@(root->view.can_undo),@"canRedo":@(root->view.can_redo),@"carets":carets,
    @"accountInput":Text(root->account_input),@"signedIn":@(root->view.signed_in),@"accountBusy":@(root->view.account_busy),
    @"credentialRequest":@(root->credential_request),@"credentialMode":@(root->credential_mode),@"joinRequest":@(root->join_request),@"copyRequest":@(root->copy_request),
    @"labels":labels,@"controls":controls,@"buttons":buttons,@"choices":choices,@"logo":logo,@"updatesEnabled":@(root->updates_enabled),@"diagnosticsEnabled":@(root->diagnostics_enabled),
    @"title":Text(root->presenter->title->Resolve(0)),@"localeInput":Text(root->locale_input),@"releaseInput":Text(root->release_input),
    @"canApply":@(root->update.can_switch),@"candidateReady":@(root->update.candidate_ready),@"prefabReady":@(root->control_clone.is_valid())};
}
- (NSArray<NSDictionary*>*)layoutWidth:(double)width height:(double)height measurements:(NSArray<NSDictionary*>*)values {
  auto* root=session->Mirror();if(!root)return @[];
  std::vector<ui::UiLayoutMeasurement> measurements;
  for(NSDictionary* value in values){
    unsigned id=[value[@"id"]unsignedIntValue];double w=[value[@"width"]doubleValue],h=[value[@"height"]doubleValue];
    measurements.push_back({id,id==gui::kDocument?0:w,h,w,h});
  }
  auto layout=ui::ComputeUiConstraintLayout(root->layout_state->EffectiveRoot(),width,height,measurements);
  if(!layout.valid)std::abort();NSMutableArray* rectangles=[NSMutableArray array];
  for(auto const& rect:layout.controls)[rectangles addObject:@{@"id":@(rect.control_id),@"x":@(rect.x),@"y":@(rect.y),@"width":@(rect.width),@"height":@(rect.height)}];
  return rectangles;
}
@end
