#import <AppKit/AppKit.h>
#import "AcceptanceBridge.h"
#include <cmath>
#include <cstdio>
static void Walk(id element, NSMutableSet* visited, void (^visit)(id)) {
  if (!element) return;
  auto key = [NSValue valueWithPointer:(__bridge void*)element];
  if ([visited containsObject:key]) return;
  [visited addObject:key]; visit(element);
  if ([element respondsToSelector:@selector(accessibilityChildren)]) {
    for (id child in [(id<NSAccessibility>)element accessibilityChildren]) Walk(child, visited, visit);
  }
  if ([element isKindOfClass:NSView.class]) {
    for (NSView* child in [(NSView*)element subviews]) Walk(child, visited, visit);
  }
}
BOOL ATChatPress(id root, NSString* identifier) {
  __block BOOL pressed = NO;
  Walk(root, [NSMutableSet set], ^(id element) {
    if (!pressed && [element respondsToSelector:@selector(accessibilityIdentifier)] &&
        [[(id<NSAccessibility>)element accessibilityIdentifier] isEqual:identifier] &&
        [element respondsToSelector:@selector(accessibilityPerformPress)]) {
      pressed = [(id<NSAccessibility>)element accessibilityPerformPress];
    }
  });
  return pressed;
}
NSArray<NSString*>* ATChatVisibleStrings(id root) {
  NSMutableArray* strings = [NSMutableArray array];
  Walk(root, [NSMutableSet set], ^(id element) {
    for (NSString* selector in @[@"accessibilityValue", @"accessibilityLabel"]) {
      SEL sel = NSSelectorFromString(selector);
      if ([element respondsToSelector:sel]) {
        id value = ((id (*)(id, SEL))[element methodForSelector:sel])(element, sel);
        if ([value isKindOfClass:NSString.class] && [value length]) [strings addObject:value];
      }
    }
  });
  return strings;
}

NSRect ATChatFrame(id root, NSString* identifier) {
  __block NSRect frame = NSZeroRect;
  Walk(root, [NSMutableSet set], ^(id element) {
    if ([element respondsToSelector:@selector(accessibilityIdentifier)] &&
        [[(id<NSAccessibility>)element accessibilityIdentifier] isEqual:identifier] &&
        [element respondsToSelector:@selector(accessibilityFrame)]) {
      frame = [(id<NSAccessibility>)element accessibilityFrame];
    }
  });
  return frame;
}

BOOL ATChatEnabled(id root, NSString* identifier) {
  __block BOOL enabled = NO;
  Walk(root, [NSMutableSet set], ^(id element) {
    if ([element respondsToSelector:@selector(accessibilityIdentifier)] &&
        [[(id<NSAccessibility>)element accessibilityIdentifier] isEqual:identifier] &&
        [element respondsToSelector:@selector(isAccessibilityEnabled)]) {
      enabled = [(id<NSAccessibility>)element isAccessibilityEnabled];
    }
  });
  return enabled;
}

NSArray<NSDictionary*>* ATChatAccessibilityTree(id root) {
  NSMutableArray<NSDictionary*>* nodes = [NSMutableArray array];
  Walk(root, [NSMutableSet set], ^(id element) {
    id<NSAccessibility> native = element;
    if (![native respondsToSelector:@selector(accessibilityIdentifier)]) return;
    NSString* identifier = native.accessibilityIdentifier;
    if (![identifier hasPrefix:@"chat."]) return;
    NSRect frame = [native respondsToSelector:@selector(accessibilityFrame)]
        ? native.accessibilityFrame : NSZeroRect;
    NSString* role = [native respondsToSelector:@selector(accessibilityRole)]
        ? native.accessibilityRole : nil;
    NSString* label = [native respondsToSelector:@selector(accessibilityLabel)]
        ? native.accessibilityLabel : nil;
    NSMutableDictionary* node = [@{@"id":identifier, @"role":role ?: @"",
      @"label":label ?: @"", @"frame":@[@(frame.origin.x), @(frame.origin.y),
        @(frame.size.width), @(frame.size.height)]} mutableCopy];
    if ([native respondsToSelector:@selector(isAccessibilityEnabled)])
      node[@"enabled"] = @(native.accessibilityEnabled);
    if (![nodes containsObject:node]) [nodes addObject:node];
  });
  return nodes;
}

static NSScrollView* TranscriptScrollView(id root) {
  if (![root isKindOfClass:NSView.class]) return nil;
  __block NSScrollView* match = nil;
  __block BOOL ambiguous = NO;
  Walk(root, [NSMutableSet set], ^(id element) {
    if (ambiguous || ![element isKindOfClass:NSScrollView.class]) return;
    NSScrollView* scroll = element;
    if (![scroll.accessibilityIdentifier isEqualToString:@"chat.messages"] ||
        !scroll.window || ![scroll isDescendantOf:root] ||
        scroll.isHiddenOrHasHiddenAncestor || NSIsEmptyRect(scroll.visibleRect)) return;
    if (![scroll.documentView isKindOfClass:NSTextView.class]) return;
    NSTextView* editor = (NSTextView*)scroll.documentView;
    if (editor.isEditable || editor.isFieldEditor || editor.isHiddenOrHasHiddenAncestor ||
        editor.enclosingScrollView != scroll ||
        !NSIntersectsRect(editor.visibleRect, scroll.documentVisibleRect)) return;
    if (match && match != scroll) ambiguous = YES;
    match = scroll;
  });
  return ambiguous ? nil : match;
}

NSDictionary* ATChatTranscriptViewport(id root) {
  NSScrollView* scroll = TranscriptScrollView(root);
  if (!scroll) return nil;
  NSTextView* editor = (NSTextView*)scroll.documentView;
  NSRect const visible = scroll.documentVisibleRect;
  NSRect const document = scroll.documentView.bounds;
  return @{@"offset":@(NSMinY(visible) - NSMinY(document)),
           @"extent":@(MAX(0, NSHeight(document) - NSHeight(visible))),
           @"height":@(NSHeight(visible)), @"editable":@(editor.isEditable)};
}

BOOL ATChatScrollTranscript(id root, double fraction) {
  NSScrollView* scroll = TranscriptScrollView(root);
  if (!scroll) return NO;
  NSClipView* clip = scroll.contentView;
  CGFloat const target = NSMinY(scroll.documentView.frame) + fraction *
      MAX(0, NSHeight(scroll.documentView.frame) - NSHeight(clip.bounds));
  CGFloat const before = NSMinY(clip.bounds);
  auto const delta = static_cast<int32_t>(std::lround(before - target));
  if (delta == 0) return YES;
  // Dispatch a wheel input directly to this fixture's native scroll view.
  CGEventRef event = CGEventCreateScrollWheelEvent(nullptr, kCGScrollEventUnitPixel, 1, delta);
  if (!event) return NO;
  NSEvent* wheel = [NSEvent eventWithCGEvent:event];
  CFRelease(event);
  if (!wheel) return NO;
  [scroll scrollWheel:wheel];
  std::fprintf(stderr, "CHATWHEEL target=%.2f before=%.2f after=%.2f delta=%.2f\n",
               target, before, NSMinY(clip.bounds), wheel.scrollingDeltaY);
  return YES;
}

// SwiftUI materializes its accessibility nodes only when accessibility is
// active. Enable it for this test host; this legacy setter has no typed peer.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
void ATChatEnableAccessibility(void) {
  [NSApp accessibilitySetValue:@YES forAttribute:@"AXManualAccessibility"];
  [NSApp accessibilitySetValue:@YES forAttribute:@"AXEnhancedUserInterface"];
}
#pragma clang diagnostic pop
