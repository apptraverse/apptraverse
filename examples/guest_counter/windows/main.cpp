#include "session.h"

int main() {
  auto profile = apptraverse::ResolveDesktopProfile("GuestCounter");
  return profile ? guest_counter::RunWindow(*profile) : 2;
}
