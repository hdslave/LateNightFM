#import <Cocoa/Cocoa.h>
#include "desktop.h"
using latenightfm::Desktop;
@interface LATENIGHTFM_VIEW : NSView {
  @public
    Desktop *panel;
    NSTimer *timer;
}
- (void)updateImage:(NSTimer *)sender;
- (void)setRunning:(BOOL)on;
@end
@implementation LATENIGHTFM_VIEW
- (BOOL)isOpaque {
    return YES;
}
- (BOOL)isFlipped {
    return YES;
}
- (void)drawRect:(NSRect)rect {
    if (!panel)
        return;
    auto color = CGColorSpaceCreateDeviceRGB();
    auto ctx = CGBitmapContextCreate(panel->pixels, Desktop::w, Desktop::h, 8, 4 * Desktop::w, color,
                                     kCGImageAlphaNoneSkipFirst | kCGBitmapByteOrder32Little);
    auto image = CGBitmapContextCreateImage(ctx);
    CGContextRef target = NSGraphicsContext.currentContext.CGContext;
    CGContextSaveGState(target);
    CGContextTranslateCTM(target, 0, Desktop::h);
    CGContextScaleCTM(target, 1, -1);
    CGContextDrawImage(target, CGRectMake(0, 0, Desktop::w, Desktop::h), image);
    CGContextRestoreGState(target);
    CGImageRelease(image);
    CGContextRelease(ctx);
    CGColorSpaceRelease(color);
}
- (void)setRunning:(BOOL)on {
    [timer invalidate];
    timer = nil;
    if (on) {
        timer = [NSTimer timerWithTimeInterval:1. / 30
                                        target:self
                                      selector:@selector(updateImage:)
                                      userInfo:nil
                                       repeats:YES];
        [[NSRunLoop mainRunLoop] addTimer:timer forMode:NSRunLoopCommonModes];
    }
}
- (void)updateImage:(NSTimer *)sender {
    if (panel && panel->paintNow())
        [self setNeedsDisplay:YES];
}
- (void)send:(NSEvent *)e phase:(int)phase {
    NSPoint pt = [self convertPoint:e.locationInWindow fromView:nil];
    if (panel)
        panel->pointer(phase, int(pt.x), int(pt.y));
    [self updateImage:nil];
}
- (void)mouseDown:(NSEvent *)e {
    [self send:e phase:0];
}
- (void)mouseDragged:(NSEvent *)e {
    [self send:e phase:1];
}
- (void)mouseUp:(NSEvent *)e {
    [self send:e phase:2];
}
@end
namespace latenightfm {
bool Desktop::attach(void *parent) {
    if (!parent || native)
        return false;
    auto *v = [[LATENIGHTFM_VIEW alloc] initWithFrame:NSMakeRect(0, 0, w, h)];
    if (!v)
        return false;
    v->panel = this;
    native = v;
    [(NSView *)parent addSubview:v];
    return true;
}
void Desktop::remove() {
    if (!native)
        return;
    auto *v = (LATENIGHTFM_VIEW *)native;
    [v setRunning:NO];
    v->panel = nullptr;
    [v removeFromSuperview];
    [v release];
    native = nullptr;
}
bool Desktop::show(bool on) {
    if (!native)
        return false;
    auto *v = (LATENIGHTFM_VIEW *)native;
    [v setHidden:!on];
    [v setRunning:on];
    return true;
}
} // namespace latenightfm
