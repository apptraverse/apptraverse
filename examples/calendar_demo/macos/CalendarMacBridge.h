#import <Foundation/Foundation.h>
#import "apptraverse/platform/macos/ATMacApplicationBridge.h"

NS_ASSUME_NONNULL_BEGIN

@interface ATMacCalendarRow : NSObject
@property(nonatomic, readonly) uint64_t identity;
@property(nonatomic, readonly) NSString* title;
@end

@interface ATMacCalendarChoice : NSObject
@property(nonatomic, readonly) uint64_t identity;
@property(nonatomic, readonly) uint64_t parent;
@property(nonatomic, readonly) uint32_t control;
@property(nonatomic, readonly) NSString* title;
@property(nonatomic, readonly) NSArray<NSString*>* items;
@property(nonatomic, readonly) NSInteger selected;
@end

@interface ATMacCalendarState : NSObject
@property(nonatomic, readonly) uint64_t mainToken;
@property(nonatomic, readonly) uint64_t widgetToken;
@property(nonatomic, readonly) uint32_t statusControl, clockControl, meetingControl, listControl;
@property(nonatomic, readonly) BOOL mainVisible;
@property(nonatomic, readonly) BOOL widgetVisible;
@property(nonatomic, readonly) BOOL mainMaximized;
@property(nonatomic, readonly) BOOL widgetMaximized;
@property(nonatomic, readonly) BOOL pinned;
@property(nonatomic, readonly) BOOL refreshEnabled;
@property(nonatomic, readonly) NSInteger language;
@property(nonatomic, readonly) NSInteger theme;
@property(nonatomic, readonly) NSInteger horizon;
@property(nonatomic, readonly) NSInteger period;
@property(nonatomic, readonly) NSInteger status;
@property(nonatomic, readonly) NSInteger meetingCount;
@property(nonatomic, readonly) int64_t lastSync;
@property(nonatomic, readonly) NSString* statusText;
@property(nonatomic, readonly) NSString* clockText;
@property(nonatomic, readonly) NSString* nextMeetingText;
@property(nonatomic, readonly) NSArray<ATMacCalendarChoice*>* choices;
@property(nonatomic, readonly) NSArray<ATMacCalendarRow*>* rows;
@property(nonatomic, readonly) NSInteger topRow;
@property(nonatomic, readonly) NSString* topMeeting;
@property(nonatomic, readonly) uint64_t reminderSequence;
@property(nonatomic, readonly) NSString* reminderTitle;
@property(nonatomic, readonly) NSString* reminderURL;
@end

#ifdef __cplusplus
extern "C"
#endif
void ATRegisterMacCalendarApplication(void);

@interface ATMacCalendarApplication : NSObject
- (instancetype)initWithProfileDirectory:(nullable NSString*)directory
                                 publish:(void (^)(ATMacCalendarState*))publish
    NS_SWIFT_NAME(init(profileDirectory:publish:));
- (ATMacApplicationBridge*)makeBridge:(id<ATMacApplicationBridgeDelegate>)delegate;
- (void)selectSetting:(NSInteger)setting value:(NSInteger)value;
- (void)windowAction:(NSInteger)action;
- (void)setTopRow:(uint64_t)identity;
- (void)choose:(uint64_t)identity item:(NSInteger)item;
- (void)refresh;
- (void)observeSystemAppearance;
- (void)tick;
- (void)acknowledge:(uint64_t)sequence;
@end

NS_ASSUME_NONNULL_END
