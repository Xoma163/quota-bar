#import <AppKit/AppKit.h>

@interface QBPreferences : NSObject
@property(nonatomic, readonly) NSWindow* window;
@property(nonatomic, copy) void (^command)(NSString*);
- (void)show;
- (void)render:(NSDictionary*)model;
@end
