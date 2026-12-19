#import <Foundation/Foundation.h>

#include "../desktop_profile_base.h"

namespace apptraverse::detail {

std::optional<std::filesystem::path> DesktopProfileBase(DesktopProfileKind) {
  @autoreleasepool {
    NSArray<NSURL*>* directories = [[NSFileManager defaultManager]
        URLsForDirectory:NSApplicationSupportDirectory inDomains:NSUserDomainMask];
    char const* directory = directories.firstObject.fileSystemRepresentation;
    if (!directory) return std::nullopt;
    return std::filesystem::path{directory};
  }
}

}  // namespace apptraverse::detail
