#import <Foundation/Foundation.h>
NS_ASSUME_NONNULL_BEGIN
@interface ATEditorBridge : NSObject
- (instancetype)initWithProfile:(NSString*)profile name:(NSString*)name host:(BOOL)host invite:(NSString*)invite changed:(void (^)(void))changed;
- (BOOL)start;
- (void)configureAccounts:(NSString*)service;
- (void)configureMailbox:(NSString*)service;
- (void)setCapturePath:(NSString*)path;
- (void)configureUpdatesWithInstallation:(NSString*)installation store:(NSString*)store provider:(NSString*)provider;
- (void)stop;
- (void)checkpoint:(void (^)(BOOL))completion;
- (NSDictionary*)snapshot;
- (void)edit:(NSString*)text revision:(uint64_t)revision sequence:(uint64_t)sequence;
- (void)selection:(uint64_t)start end:(uint64_t)end revision:(uint64_t)revision;
- (void)editInvite:(NSString*)text;
- (void)editAccount:(NSString*)text;
- (void)submitCredentials:(unsigned)mode password:(NSString*)password;
- (void)editUpdateInput:(unsigned)role text:(NSString*)text;
- (void)selectChoice:(unsigned)role value:(NSString*)value;
- (void)submitPrivateJoin:(NSString*)invitation;
- (void)copyPrivateInvitation;
- (void)action:(unsigned)action;
- (NSArray<NSDictionary*>*)layoutWidth:(double)width height:(double)height measurements:(NSArray<NSDictionary*>*)measurements;
@end
NS_ASSUME_NONNULL_END
