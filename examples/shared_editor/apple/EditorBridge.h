#import <Foundation/Foundation.h>
#import <TargetConditionals.h>
#if TARGET_OS_IOS
#import "apptraverse/platform/ios/ATIosApplicationBridge.h"
#endif
NS_ASSUME_NONNULL_BEGIN
@interface ATEditorBridge : NSObject
- (instancetype)initWithProfile:(NSString*)profile name:(NSString*)name host:(BOOL)host invite:(NSString*)invite changed:(void (^)(void))changed;
- (BOOL)start;
- (void)configureAccounts:(NSString*)service;
- (void)configureMailbox:(NSString*)service;
- (void)configurePush:(NSString*)service;
- (void)registerApplePushToken:(NSString*)address;
- (void)configureGooglePython:(NSString*)python helper:(NSString*)helper;
- (void)setCapturePath:(NSString*)path;
- (void)configureUpdatesWithInstallation:(NSString*)installation store:(NSString*)store provider:(NSString*)provider;
- (void)stop;
- (void)checkpoint:(void (^)(BOOL))completion;
- (NSDictionary*)snapshot;
- (void)edit:(NSString*)text revision:(uint64_t)revision sequence:(uint64_t)sequence;
- (void)selection:(uint64_t)start end:(uint64_t)end revision:(uint64_t)revision;
- (void)editInvite:(NSString*)text;
- (void)editAccount:(NSString*)text;
- (void)editPrefabLabel:(NSString*)text;
- (void)submitCredentials:(unsigned)mode password:(NSString*)password;
- (void)editUpdateInput:(unsigned)role text:(NSString*)text;
- (void)selectChoice:(unsigned)role value:(NSString*)value;
- (void)submitPrivateJoin:(NSString*)invitation;
- (void)copyPrivateInvitation;
- (void)action:(unsigned)action;
#if TARGET_OS_OSX
- (void)attachWindow:(id)window;
- (void)observeEnvironment;
#else
- (void)observeMobileSettings:(ATIosDeviceSettings)settings;
- (void)reportMobileViewportWidth:(int)width height:(int)height NS_SWIFT_NAME(reportMobileViewport(width:height:));
#endif
- (NSArray<NSDictionary*>*)layoutWidth:(double)width height:(double)height measurements:(NSArray<NSDictionary*>*)measurements;
@end
NS_ASSUME_NONNULL_END
