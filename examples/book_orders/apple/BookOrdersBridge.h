#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@interface ATBookOrdersBridge : NSObject
- (instancetype)initWithProfile:(NSString *)profile
                           name:(NSString *)name
                         online:(BOOL)online
                        version:(NSInteger)version
                        changed:(void (^)(void))changed;
- (NSDictionary<NSString *, id> *)snapshot;
- (void)submit:(NSInteger)action fields:(NSDictionary<NSString *, id> *)fields;
- (void)savePreferences:(NSDictionary<NSString *, id> *)fields;
- (nullable NSNumber *)parseAmount:(NSString *)amount;
- (NSString *)formatAmount:(long long)amount;
- (NSString *)formatDate:(long long)date;
- (void)stop;
@end

NS_ASSUME_NONNULL_END
