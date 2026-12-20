// An isolated Xvfb panel. The server reparents the docked icon when this
// process exits, just as it does when the desktop panel is restarted.
#include <X11/Xlib.h>

#include <cstdio>

int main() {
  auto* display = XOpenDisplay(nullptr);
  if (!display || DefaultScreen(display) != 0) return 1;
  auto const root = DefaultRootWindow(display);
  auto const tray = XInternAtom(display, "_NET_SYSTEM_TRAY_S0", False);
  if (XGetSelectionOwner(display, tray) != None) return 2;
  auto const panel = XCreateSimpleWindow(display, root, 0, 0, 48, 48, 0, 0, 0);
  auto const opcode = XInternAtom(display, "_NET_SYSTEM_TRAY_OPCODE", False);
  XSetSelectionOwner(display, tray, panel, CurrentTime);
  XMapWindow(display, panel);
  if (XGetSelectionOwner(display, tray) != panel) return 3;
  std::puts("ready");
  std::fflush(stdout);
  for (;;) {
    XEvent event{};
    XNextEvent(display, &event);
    if (event.type != ClientMessage || event.xclient.message_type != opcode ||
        event.xclient.data.l[1] != 0) continue;  // SYSTEM_TRAY_REQUEST_DOCK
    auto const icon = static_cast<Window>(event.xclient.data.l[2]);
    XAddToSaveSet(display, icon);
    XReparentWindow(display, icon, panel, 0, 0);
    XMapWindow(display, icon);
    XEvent embedded{};
    embedded.xclient.type = ClientMessage;
    embedded.xclient.window = icon;
    embedded.xclient.message_type = XInternAtom(display, "_XEMBED", False);
    embedded.xclient.format = 32;
    embedded.xclient.data.l[1] = 0;  // XEMBED_EMBEDDED_NOTIFY
    embedded.xclient.data.l[3] = panel;
    XSendEvent(display, icon, False, NoEventMask, &embedded);
    XFlush(display);
  }
}
