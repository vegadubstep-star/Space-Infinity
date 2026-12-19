// Cocoa setup and evidence for the native keyboard regression in the
// command-line smoke executable; never linked into the shipping VST3.
#import <AppKit/AppKit.h>
#import <CoreFoundation/CoreFoundation.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <iostream>

namespace macnativekeyboard {
void pump()
{
    @autoreleasepool {
        // A console executable does not enter NSApplication's normal UI event
        // loop. Give WindowServer activation/ordering and JUCE timers a bounded
        // event turn, as JUCE's Mac message manager does in a modal loop.
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.01, true);
        if (NSEvent* event = [NSApp nextEventMatchingMask:NSEventMaskAny
                                               untilDate:[NSDate dateWithTimeIntervalSinceNow:0.002]
                                                  inMode:NSDefaultRunLoopMode
                                                 dequeue:YES])
            [NSApp sendEvent:event];
        [NSApp updateWindows];
    }
}

void prepareApplication()
{
    @autoreleasepool {
        NSApplication* app = [NSApplication sharedApplication];
        const auto oldPolicy = [app activationPolicy];
        const BOOL changed = [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        // ScopedJuceInitialiser_GUI creates NSApplication but the smoke console
        // main never runs it. Finish launching this isolated test process.
        if (![app isRunning])
            [app finishLaunching];
        [app activateIgnoringOtherApps:YES];
        for (int i=0; i<12; ++i) pump();
        std::cout << "MAC_NATIVE_APP policy before=" << long(oldPolicy)
                  << " after=" << long([app activationPolicy])
                  << " policy accepted=" << int(changed)
                  << " active=" << int([app isActive]) << std::endl;
    }
}

static NSView* getView(juce::Component& top)
{
    auto* peer = top.getPeer();
    if (peer == nullptr) return nil;
#if __has_feature(objc_arc)
    return (__bridge NSView*) peer->getNativeHandle();
#else
    return (NSView*) peer->getNativeHandle();
#endif
}

void showWindow(juce::Component& top)
{
    @autoreleasepool {
        NSWindow* window = [getView(top) window];
        if (window == nil) return; // actual peer and native hit checks still fail
        [NSApp activateIgnoringOtherApps:YES];
        [window makeKeyAndOrderFront:nil];
        [window orderFrontRegardless];
        for (int i=0; i<12; ++i) pump();
    }
}

void describeHit(juce::Component& top, juce::Point<int> point)
{
    @autoreleasepool {
        NSView* view = getView(top);
        NSWindow* window = [view window];
        if (view == nil || window == nil) {
            std::cout << "MAC_NATIVE_HIT missing Cocoa view or window" << std::endl;
            return;
        }
        const NSPoint local = NSMakePoint(point.x, point.y);
        const NSRect frame = [view frame];
        const NSRect bounds = [view bounds];
        const NSRect windowFrame = [window frame];
        const NSPoint inWindow = [view convertPoint:local toView:nil];
        // Mirror the exact JUCE 8.0.7 Cocoa peer screen point construction,
        // and compare it with AppKit's native screen conversion.
        const NSPoint juceScreen = NSMakePoint(windowFrame.origin.x+inWindow.x, windowFrame.origin.y+inWindow.y);
        const NSPoint cocoaScreen = [window convertRectToScreen:NSMakeRect(inWindow.x,inWindow.y,1,1)].origin;
        const NSInteger topAtJuce = [NSWindow windowNumberAtPoint:juceScreen belowWindowWithWindowNumber:0];
        const NSInteger topAtCocoa = [NSWindow windowNumberAtPoint:cocoaScreen belowWindowWithWindowNumber:0];
        NSView* parent = [view superview];
        NSView* hit = [view hitTest:parent != nil ? [view convertPoint:local toView:parent] : local];
        std::cout << "MAC_NATIVE_HIT app active=" << int([NSApp isActive])
                  << " key=" << int([window isKeyWindow]) << " visible=" << int([window isVisible])
                  << " occlusion=" << static_cast<unsigned long>([window occlusionState])
                  << " window=" << long([window windowNumber])
                  << " atJuce=" << long(topAtJuce) << " atCocoa=" << long(topAtCocoa)
                  << " viewFrame=" << [NSStringFromRect(frame) UTF8String]
                  << " viewBounds=" << [NSStringFromRect(bounds) UTF8String]
                  << " windowFrame=" << [NSStringFromRect(windowFrame) UTF8String]
                  << " local=" << [NSStringFromPoint(local) UTF8String]
                  << " juceScreen=" << [NSStringFromPoint(juceScreen) UTF8String]
                  << " cocoaScreen=" << [NSStringFromPoint(cocoaScreen) UTF8String]
                  << " viewHit=" << int(hit==view)
                  << " descendantHit=" << int(hit!=nil && [hit isDescendantOf:view])
                  << " peerContains=" << int(top.getPeer()->contains(point,true))
                  << std::endl;
    }
}
}
