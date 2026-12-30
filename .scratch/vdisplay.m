// A Retina virtual display, made the main one, for sharp screenshots on a machine without a screen.
#import <Cocoa/Cocoa.h>
@interface CGVirtualDisplayMode : NSObject
- (instancetype)initWithWidth:(unsigned int)w height:(unsigned int)h refreshRate:(double)r;
@end
@interface CGVirtualDisplaySettings : NSObject
@property(retain) NSArray *modes; @property unsigned int hiDPI;
@end
@interface CGVirtualDisplayDescriptor : NSObject
@property(retain) NSString *name; @property unsigned int maxPixelsWide, maxPixelsHigh, productID, vendorID, serialNum;
@property CGSize sizeInMillimeters; @property(retain) dispatch_queue_t queue;
@end
@interface CGVirtualDisplay : NSObject
- (instancetype)initWithDescriptor:(CGVirtualDisplayDescriptor *)d;
- (BOOL)applySettings:(CGVirtualDisplaySettings *)s;
@property(readonly) unsigned int displayID;
@end
int main(void) { @autoreleasepool {
  Class D = NSClassFromString(@"CGVirtualDisplayDescriptor"), S = NSClassFromString(@"CGVirtualDisplaySettings"), M = NSClassFromString(@"CGVirtualDisplayMode"), V = NSClassFromString(@"CGVirtualDisplay");
  if (!D || !V) { printf("no virtual displays here\n"); return 1; }
  CGVirtualDisplayDescriptor *d = [D new];
  d.name = @"Retina"; d.maxPixelsWide = 2880; d.maxPixelsHigh = 1800; d.sizeInMillimeters = CGSizeMake(330, 206);
  d.productID = 0x1234; d.vendorID = 0x3456; d.serialNum = 1; d.queue = dispatch_get_main_queue();
  CGVirtualDisplay *v = [[V alloc] initWithDescriptor:d];
  CGVirtualDisplaySettings *s = [S new]; s.hiDPI = 1;
  s.modes = @[[[M alloc] initWithWidth:1440 height:900 refreshRate:60]];
  printf("virtual display %u, settings %d\n", v.displayID, [v applySettings:s]); fflush(stdout);
  [NSThread sleepForTimeInterval:2];
  CGDirectDisplayID id = v.displayID, old = CGMainDisplayID();
  NSArray *modes = (__bridge_transfer NSArray *)CGDisplayCopyAllDisplayModes(id, (__bridge CFDictionaryRef)@{(__bridge NSString *)kCGDisplayShowDuplicateLowResolutionModes: @YES});
  CGDisplayModeRef retina = NULL;
  for (id_t i = 0; i < modes.count; i++) { CGDisplayModeRef m = (__bridge CGDisplayModeRef)modes[i];
    if (CGDisplayModeGetPixelWidth(m) == 2 * CGDisplayModeGetWidth(m) && (!retina || CGDisplayModeGetWidth(m) > CGDisplayModeGetWidth(retina))) retina = m; }
  CGDisplayConfigRef c; CGBeginDisplayConfiguration(&c);
  if (retina) CGConfigureDisplayWithDisplayMode(c, id, retina, NULL);
  CGConfigureDisplayOrigin(c, id, 0, 0);
  if (old != id) CGConfigureDisplayOrigin(c, old, 1440, 0);
  printf("arranged: %d, retina mode: %d, main is virtual: %d\n", CGCompleteDisplayConfiguration(c, kCGConfigureForSession), retina != NULL, CGMainDisplayID() == id); fflush(stdout);
  [[NSRunLoop mainRunLoop] run];
} return 0; }
