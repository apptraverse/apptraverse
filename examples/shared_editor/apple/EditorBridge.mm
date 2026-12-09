#import "EditorBridge.h"
#import <TargetConditionals.h>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#include "editor_ui_session.h"
#include "editor_supply_presenters.h"
#include "apptraverse/ui/ui_constraint_layout.h"
#if TARGET_OS_OSX
#include "apptraverse/platform/macos/macos_application_bridge.h"
#else
#include "apptraverse/platform/ios/ios_application_bridge.h"
#endif
namespace gui=apptraverse::example::shared_editor::gui;
namespace ui=apptraverse::ui;
static NSString* Text(std::string const& value){
  auto result=[[NSString alloc]initWithBytes:value.data() length:value.size() encoding:NSUTF8StringEncoding];
  if(!result)std::abort();return result;
}
static std::string Utf8(NSString* value){
  auto data=[value dataUsingEncoding:NSUTF8StringEncoding allowLossyConversion:NO];
  if(!data)std::abort();if(!data.length)return {};return {static_cast<char const*>(data.bytes),data.length};
}
@implementation ATEditorBridge {
  std::unique_ptr<gui::Session> session;
  NSString* profile;
  void(^changed)(void);
  int lock;
  BOOL started,stopped;
  NSString* capturePath;
}
- (instancetype)initWithProfile:(NSString*)path name:(NSString*)name host:(BOOL)host invite:(NSString*)invite changed:(void (^)(void))callback {
  if((self=[super init])){
    gui::EnsureUiRegistration();
#if TARGET_OS_OSX
    auto environment=ui::macos::ReadMacDeviceEnvironment();
#else
    ui::UiDeviceEnvironment environment{};
#endif
    gui::ConfigurePortableFactories([environment](ui::UiDeviceState& device){device.ObserveEnvironment(environment,ui::UiEnvironmentReason::kStartup);});
    profile=[path copy];changed=[callback copy];lock=-1;
    __weak ATEditorBridge* weakSelf=self;
    session=std::make_unique<gui::Session>(path.fileSystemRepresentation,Utf8(name),host,Utf8(invite),[weakSelf]{
      dispatch_async(dispatch_get_main_queue(),^{
        ATEditorBridge* bridge=weakSelf;
        if(bridge&&!bridge->stopped&&bridge->session->ApplyPublication(nullptr)){
          bridge->changed();
          if(bridge->capturePath){
            NSError* error=nil;NSData* data=[NSJSONSerialization dataWithJSONObject:[bridge snapshot] options:NSJSONWritingPrettyPrinted error:&error];
            if(!data||![data writeToFile:bridge->capturePath options:NSDataWritingAtomic error:&error])NSLog(@"Editor UI capture failed: %@",error);
          }
        }
      });
    });
  }return self;
}
- (BOOL)start {
  if(stopped)return NO;if(started)return YES;
  std::error_code error;std::filesystem::create_directories(profile.fileSystemRepresentation,error);if(error)return NO;
  auto file=[profile stringByAppendingPathComponent:@".editor.lock"];
  lock=open(file.fileSystemRepresentation,O_CREAT|O_RDWR,0600);
  if(lock<0)return NO;if(flock(lock,LOCK_EX|LOCK_NB)){close(lock);lock=-1;return NO;}
  started=YES;session->Start();return YES;
}
- (void)configureAccounts:(NSString*)service {if(service.length)session->ConfigureAccounts(Utf8(service));}
- (void)configureMailbox:(NSString*)service {if(service.length)session->ConfigureMailbox(Utf8(service));}
- (void)setCapturePath:(NSString*)path {if(!started)capturePath=[path copy];}
- (void)stop {if(stopped)return;stopped=YES;session->Stop();if(lock>=0){close(lock);lock=-1;}}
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
- (void)submitCredentials:(unsigned)mode password:(NSString*)password {if(!stopped)session->Proxy().Invoke(gui::RootId(),&gui::EditorUi::SubmitCredentials,mode,Utf8(password));}
- (void)action:(unsigned)action {if(!stopped)session->Proxy().Invoke(gui::RootId(),&gui::EditorUi::Action,action);}
- (NSDictionary*)snapshot {
  auto* root=session->Mirror();if(!root)return @{@"loaded":@NO};
  NSMutableArray* carets=[NSMutableArray array];
  for(auto const& peer:root->view.carets){
    if(peer.uid==root->view.local_uid)continue;
    [carets addObject:@{@"uid":Text(peer.uid),@"name":Text(peer.name),@"start":@(peer.start),@"end":@(peer.end)}];
  }
  return @{@"loaded":@YES,@"text":Text(root->view.text),@"uid":Text(root->view.local_uid),
    @"status":Text(root->view.status+" | "+root->view.account_status),@"invite":Text(root->invite),@"revision":@(root->view.revision),
    @"sequence":@(root->view.edit_sequence),@"ready":@(root->view.ready),@"inRoom":@(root->view.in_room),
    @"canUndo":@(root->view.can_undo),@"canRedo":@(root->view.can_redo),@"carets":carets,
    @"accountInput":Text(root->account_input),@"signedIn":@(root->view.signed_in),@"accountBusy":@(root->view.account_busy),
    @"credentialRequest":@(root->credential_request),@"credentialMode":@(root->credential_mode),@"shareInvite":Text(root->view.invite)};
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
