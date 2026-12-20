"""Exercise the Windows lifecycle example through Win32 controls and a provider."""
import argparse
import ctypes
from ctypes import wintypes
import json
import pathlib
import struct
import subprocess
import time

from test_update_lab import read_snapshot


USER32 = ctypes.WinDLL("user32", use_last_error=True)
KERNEL32 = ctypes.WinDLL("kernel32", use_last_error=True)
ENUM_WINDOWS = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
USER32.EnumWindows.argtypes = [ENUM_WINDOWS, wintypes.LPARAM]
USER32.EnumChildWindows.argtypes = [wintypes.HWND, ENUM_WINDOWS, wintypes.LPARAM]
USER32.GetWindowLongW.argtypes = [wintypes.HWND, ctypes.c_int]
USER32.GetWindowLongW.restype = wintypes.LONG
USER32.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
USER32.GetDlgItem.argtypes = [wintypes.HWND, ctypes.c_int]
USER32.GetDlgItem.restype = wintypes.HWND
USER32.FindWindowExW.argtypes = [wintypes.HWND, wintypes.HWND, wintypes.LPCWSTR, wintypes.LPCWSTR]
USER32.FindWindowExW.restype = wintypes.HWND
USER32.SendMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
USER32.SendMessageW.restype = wintypes.LPARAM
USER32.PostMessageW.argtypes = USER32.SendMessageW.argtypes
USER32.IsWindowEnabled.argtypes = [wintypes.HWND]
USER32.IsWindowVisible.argtypes = [wintypes.HWND]
USER32.GetClassNameW.argtypes = [wintypes.HWND, wintypes.LPWSTR, ctypes.c_int]
USER32.GetWindowRect.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.RECT)]
USER32.MoveWindow.argtypes = [wintypes.HWND, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int, wintypes.BOOL]
KERNEL32.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
KERNEL32.OpenProcess.restype = wintypes.HANDLE
KERNEL32.QueryFullProcessImageNameW.argtypes = [wintypes.HANDLE, wintypes.DWORD, wintypes.LPWSTR,
                                                ctypes.POINTER(wintypes.DWORD)]
KERNEL32.CloseHandle.argtypes = [wintypes.HANDLE]

LANGUAGE_LIST, RELEASE_LIST, REFRESH_BUTTON, DATA_BUTTON, EXE_BUTTON, PAUSE_BUTTON = 101, 102, 110, 111, 112, 113
TEXTURE_QUALITY_BUTTON = 114
WM_COMMAND, WM_CLOSE, BM_CLICK = 0x0111, 0x0010, 0x00F5
LB_GETCOUNT, LB_SETCURSEL, PBM_GETPOS = 0x018B, 0x0186, 0x0408
GWL_STYLE, SS_TYPEMASK, SS_BITMAP, STM_GETIMAGE = -16, 0x1F, 0x0E, 0x0173


def assert_native_bitmaps(device, hwnd, state, expected_count, revision, label):
    """Observe real SS_BITMAP/HBITMAP controls and their prepared native files."""
    paths = tuple(pathlib.Path(state[name]).resolve()
                  for name in ("bitmap", "localized_bitmap") if state.get(name))
    assert len(paths) == expected_count, (label, state)
    cache = device.root / "profile/local/bitmap-cache-v1/windows-x64/bgra32-native"
    for path in paths:
        assert path.parent == cache and path.name.endswith(f"-r{revision}.bmp"), (label, path)
        with path.open("rb") as source:
            header = source.read(54)
        assert len(header) == 54 and header[:2] == b"BM", (label, path)
        assert struct.unpack_from("<II", header, 18) == (240, 88), (label, path)
        assert struct.unpack_from("<H", header, 28)[0] == 32, (label, path)
        assert path.stat().st_size == 54 + 240 * 88 * 4, (label, path)
    observed = []
    deadline = time.monotonic() + 5
    while time.monotonic() < deadline:
        observed.clear()

        @ENUM_WINDOWS
        def visit(child, _):
            name = ctypes.create_unicode_buffer(64)
            USER32.GetClassNameW(child, name, len(name))
            style = USER32.GetWindowLongW(child, GWL_STYLE)
            if name.value.lower() == "static" and style & SS_TYPEMASK == SS_BITMAP and USER32.IsWindowVisible(child):
                observed.append((int(child), int(USER32.SendMessageW(child, STM_GETIMAGE, 0, 0))))
            return True

        USER32.EnumChildWindows(hwnd, visit, 0)
        if len(observed) == expected_count and all(image for _, image in observed):
            break
        time.sleep(0.05)
    assert len(observed) == expected_count and all(image for _, image in observed), (label, observed)
    result = {"label": label, "paths": [str(path) for path in paths],
              "native_controls": [{"hwnd": control, "hbitmap": image} for control, image in observed]}
    print(f"PASS {label}: {expected_count} visible native SS_BITMAP controls hold HBITMAPs", flush=True)
    return paths, tuple(path.stat().st_mtime_ns for path in paths), result


def own_window(installation):
    found = None
    window_class = ctypes.create_unicode_buffer(64)
    exe = ctypes.create_unicode_buffer(32768)

    @ENUM_WINDOWS
    def visit(hwnd, _):
        nonlocal found
        if not USER32.IsWindowVisible(hwnd):
            return True
        USER32.GetClassNameW(hwnd, window_class, len(window_class))
        if window_class.value != "AppTraverseUpdateLab":
            return True
        pid = wintypes.DWORD()
        USER32.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
        handle = KERNEL32.OpenProcess(0x1000, False, pid.value)
        if handle:
            try:
                size = wintypes.DWORD(len(exe))
                if KERNEL32.QueryFullProcessImageNameW(handle, 0, exe, ctypes.byref(size)):
                    path = pathlib.Path(exe.value)
                    if path.parent.parent == installation / "slots":
                        found = hwnd
                        return False
            finally:
                KERNEL32.CloseHandle(handle)
        return True

    USER32.EnumWindows(visit, 0)
    return found


def choose(hwnd, control_id, item):
    control = USER32.GetDlgItem(hwnd, control_id)
    assert control and USER32.IsWindowEnabled(control), control_id
    assert USER32.SendMessageW(control, LB_SETCURSEL, item, 0) != -1
    USER32.SendMessageW(hwnd, WM_COMMAND, (1 << 16) | control_id, control)


def click(hwnd, control_id):
    control = USER32.GetDlgItem(hwnd, control_id)
    assert control and USER32.IsWindowEnabled(control), control_id
    USER32.SendMessageW(control, BM_CLICK, 0, 0)


def native_frame(hwnd):
    rect = wintypes.RECT()
    assert USER32.GetWindowRect(hwnd, ctypes.byref(rect))
    return rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top


class Device:
    def __init__(self, args, app, directory=None):
        self.args = args
        self.app = app
        self.root = args.run / (directory or app)
        self.root.mkdir()
        self.installation = self.root / "installation"
        self.snapshot = self.root / "snapshot.json"
        self.process = None

    def command(self):
        source = ["--provider", self.args.provider] if self.args.provider else ["--store", self.args.store]
        image = self.args.seeds / "apps" / f"app-{self.app}" / "images" / "R0"
        caps = ["--texture-formats", "jpeg,bc1", "--texture-budget", "portable"] if self.args.preset_quality_only else []
        return [
            self.args.bin / "update_lab_launcher.exe", "--app", self.app,
            "--profile", self.root / "profile", "--install", self.installation,
            "--image", image, "--snapshot-file", self.snapshot, *source, *caps,
        ]

    def preview(self, suffix="preview"):
        self.snapshot = self.root / f"{suffix}.json"
        with (self.root / f"{suffix}.log").open("w", encoding="utf-8") as log:
            subprocess.run([*self.command(), "--headless"], check=True, stdout=log, stderr=log, timeout=180)
        return json.loads(read_snapshot(self.snapshot))

    def start(self, suffix):
        self.snapshot = self.root / f"{suffix}.json"
        with (self.root / f"{suffix}.log").open("w", encoding="utf-8") as log:
            self.process = subprocess.Popen([*self.command(), "--auto-close-ms", "1200000"],
                                            stdout=log, stderr=log)

    def wait(self, label, condition, timeout=150):
        deadline = time.monotonic() + timeout
        last = None
        while time.monotonic() < deadline:
            assert self.process.poll() is None, (label, self.process.returncode, last)
            if self.snapshot.is_file():
                try:
                    last = json.loads(read_snapshot(self.snapshot))
                except (OSError, json.JSONDecodeError):
                    continue
                assert last["phase"] != "error", (label, last)
                if condition(last):
                    hwnd = own_window(self.installation)
                    if hwnd:
                        return last, hwnd
            time.sleep(0.1)
        raise AssertionError((label, last))

    def close(self):
        if not self.process or self.process.poll() is not None:
            return
        hwnd = own_window(self.installation)
        if hwnd:
            USER32.PostMessageW(hwnd, WM_CLOSE, 0, 0)
        try:
            assert self.process.wait(timeout=15) == 0
        except subprocess.TimeoutExpired:
            subprocess.run(["taskkill", "/F", "/T", "/PID", str(self.process.pid)],
                           capture_output=True, check=False)
            self.process.wait(timeout=10)
            raise


def verify_retarget(args):
    device = Device(args, args.app, "retarget")
    try:
        device.start("native-retarget")
        _, hwnd = device.wait("initial offer in a new device", lambda state: state["update"]["release"] == 3)
        choose(hwnd, LANGUAGE_LIST, 1)
        _, hwnd = device.wait("partial transfer before choosing another version", lambda state:
            state["phase"] == "progress" and
            any(f["id"] == "language/0/ru" and 0 < f["received"] < f["size"] for f in state["files"]))
        choose(hwnd, RELEASE_LIST, 1)
        changed, _ = device.wait("version selection starts during the partial transfer", lambda state:
            state["phase"] == "activated" and state["ready"] and state["release"] == 1)
        assert changed["language"] == "en"
        assert "language/0/ru" not in changed["requested"]
        assert any(f["id"] == "language/0/ru" and f["received"] > 0 for f in changed["files"]), changed
        print("PASS selecting another version supersedes the pending transfer and keeps downloaded blocks", flush=True)
        return changed
    finally:
        device.close()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bin", required=True, type=pathlib.Path)
    parser.add_argument("--seeds", required=True, type=pathlib.Path)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--store", type=pathlib.Path)
    source.add_argument("--provider")
    parser.add_argument("--run", required=True, type=pathlib.Path)
    parser.add_argument("--app", default="lifecycle-demo")
    parser.add_argument("--other-app", default="lifecycle-demo-alt")
    parser.add_argument("--offers-only", type=int, metavar="LATEST")
    parser.add_argument("--pause-only", action="store_true", help="Exercise native pause and resume without fetching the EXE.")
    parser.add_argument("--bitmap-cache", action="store_true", help="Verify prepared BMP files and actual native bitmap controls in the opt-in install-file image.")
    parser.add_argument("--preset-quality-only", action="store_true",
                        help="Exercise the quality control in a preset-enabled Windows image.")
    args = parser.parse_args()
    args.bin, args.seeds, args.run = args.bin.resolve(), args.seeds.resolve(), args.run.resolve()
    if args.store:
        args.store = args.store.resolve()
    args.run.mkdir(parents=True)

    if args.preset_quality_only:
        device = Device(args, args.app)
        try:
            device.start("native-preset")
            initial, hwnd = device.wait("full-source native preset", lambda data:
                data["ready"] and data["texture_preset"] == "full-source" and data["texture_resolution"] == 240)
            button = USER32.GetDlgItem(hwnd, TEXTURE_QUALITY_BUTTON)
            assert button and USER32.IsWindowVisible(button) and USER32.IsWindowEnabled(button)
            click(hwnd, TEXTURE_QUALITY_BUTTON)
            low, _ = device.wait("native quality changed", lambda data:
                data["phase"] == "activated" and data["texture_quality"] == 1 and data["texture_resolution"] == 96)
            assert low["release"] == initial["release"] and low["executable"] == initial["executable"]
            assert low["bitmap"] != initial["bitmap"] and not low["requested"]
            with pathlib.Path(low["bitmap"]).open("rb") as preview:
                assert struct.unpack_from("<I", preview.read(54), 18)[0] == 96
            device.close()
            device.start("native-preset-restart")
            device.wait("native quality survives restart", lambda data:
                data["ready"] and data["bitmap"] == low["bitmap"] and data["texture_quality"] == 1)
            print("PASS visible Win32 quality button updates artwork locally and restores after restart", flush=True)
        finally:
            device.close()
        return

    device, other = Device(args, args.app), Device(args, args.other_app)
    preview = device.preview()
    alternate = other.preview()
    expected = 3 if args.offers_only is None else args.offers_only
    assert preview["ready"] and preview["language"] == "en" and preview["update"]["release"] == expected, preview
    assert alternate["update"]["release"] == 1 and alternate["update"]["data_only"], alternate
    print(f"PASS one provider serves independently versioned {args.app} R{expected} and {args.other_app} R1", flush=True)
    if args.offers_only is not None:
        return

    try:
        bitmap_checks = []
        device.start("native-before")
        before, hwnd = device.wait("two update options for the same R3", lambda state:
                                  state["ready"] and state["update"]["data_only"] and state["update"]["replace_executable"])
        assert before["update"]["data_bytes"] < before["update"]["download_bytes"], before
        assert USER32.SendMessageW(USER32.GetDlgItem(hwnd, LANGUAGE_LIST), LB_GETCOUNT, 0, 0) == 2
        if args.bitmap_cache:
            original_paths, original_times, check = assert_native_bitmaps(device, hwnd, before, 1, 0, "R0 installed artwork")
            bitmap_checks.append(check)
        started = time.monotonic()
        choose(hwnd, LANGUAGE_LIST, 1)
        partial, hwnd = device.wait("partial Russian with the previous English greeting", lambda state:
            state["phase"] == "progress" and state["language"] == "en" and
            any(0 < f["received"] < f["size"] and f["id"].startswith("language/") for f in state["files"]))
        assert partial["greeting"] == before["greeting"]
        received = sum(f["received"] for f in partial["files"] if f["id"].startswith("language/"))
        assert before["rate"] > 0 and time.monotonic() - started + 0.02 >= received / before["rate"]
        if args.bitmap_cache:
            partial_paths, partial_times, check = assert_native_bitmaps(device, hwnd, partial, 1, 0, "partial RU keeps installed artwork")
            assert (partial_paths, partial_times) == (original_paths, original_times)
            assert not partial.get("localized_bitmap")
            bitmap_checks.append(check)
        bar = USER32.FindWindowExW(hwnd, None, "msctls_progress32", None)
        assert bar and 0 < USER32.SendMessageW(bar, PBM_GETPOS, 0, 0) < 1000
        print("PASS actual Windows progress bar advances while English stays active", flush=True)

        for control_id in (LANGUAGE_LIST, RELEASE_LIST, REFRESH_BUTTON, DATA_BUTTON, EXE_BUTTON, PAUSE_BUTTON):
            assert USER32.IsWindowEnabled(USER32.GetDlgItem(hwnd, control_id)), control_id
        click(hwnd, REFRESH_BUTTON)
        click(hwnd, PAUSE_BUTTON)
        paused, hwnd = device.wait("pause without cancelling refresh", lambda state:
            state["phase"] == "paused" and state["commands_done"])
        assert paused["language"] == "en" and paused["requested"] == partial["requested"]
        assert paused["update"]["release"] == 3
        frozen = USER32.SendMessageW(bar, PBM_GETPOS, 0, 0)
        time.sleep(1.3)
        assert USER32.SendMessageW(bar, PBM_GETPOS, 0, 0) == frozen
        assert json.loads(read_snapshot(device.snapshot))["files"] == paused["files"]

        device.close()
        device.start("native-resumed")
        reopened, hwnd = device.wait("restart keeps download paused", lambda state:
            state["phase"] == "paused" and state["commands_done"])
        assert reopened["files"] == paused["files"] and reopened["language"] == "en"
        click(hwnd, PAUSE_BUTTON)
        print("PASS controls remain enabled; refresh, pause and restart preserve partial progress", flush=True)
        russian, hwnd = device.wait("restart resumes and activates Russian", lambda state:
            state["phase"] == "activated" and state["language"] == "ru" and state["update"]["data_only"])
        assert "resumed=0;" not in russian["message"] and russian["greeting"] != before["greeting"], russian
        if args.bitmap_cache:
            russian_paths, russian_times, check = assert_native_bitmaps(device, hwnd, russian, 2, 0, "ready RU artwork")
            assert russian_paths[:1] == original_paths and russian_times[:1] == original_times
            bitmap_checks.append(check)
        print("PASS closing and reopening resumes the transfer, then switches to Russian", flush=True)
        if args.pause_only:
            return
        click(hwnd, DATA_BUTTON)
        data, hwnd = device.wait("data-only R3 on E0", lambda state:
            state["release"] == 3 and state["executable"] == 0 and state["ready"] and state["update"]["replace_executable"])
        assert data["requested"] and all(not file.startswith("executable/") for file in data["requested"]), data
        assert data["greeting"] != russian["greeting"] and not data["update"]["data_only"], data
        if args.bitmap_cache:
            data_paths, data_times, check = assert_native_bitmaps(device, hwnd, data, 2, 1, "R3 data updates both artwork revisions")
            assert all(new != old for new, old in zip(data_paths, russian_paths))
            assert all(path.is_file() and path.stat().st_mtime_ns == timestamp
                       for path, timestamp in zip(russian_paths, russian_times))
            bitmap_checks.append(check)
        print("PASS data-only button updates R0 to R3 on E0 and offers the E1 upgrade separately", flush=True)

        old_frame = native_frame(hwnd)
        x, y, width, height = old_frame
        assert USER32.MoveWindow(hwnd, x + 12, y + 10, width + 24, height + 20, True)
        updated_frame = native_frame(hwnd)
        assert updated_frame != old_frame
        click(hwnd, EXE_BUTTON)
        full, hwnd = device.wait("update restarts with E1", lambda state:
            state["release"] == 3 and state["executable"] == 1 and state["ready"] and state["update"]["release"] == 3, 600)
        assert full["requested"] == ["executable/windows-x64/1"] and full["greeting"] == data["greeting"], full
        assert full["clone_ids"] == data["clone_ids"], full
        restored_frame = native_frame(hwnd)
        assert all(abs(expected - actual) <= 2 for expected, actual in zip(updated_frame, restored_frame)), (
            updated_frame, restored_frame)
        print("PASS EXE restart restores the native device-local window frame", flush=True)
        if args.bitmap_cache:
            full_paths, full_times, check = assert_native_bitmaps(device, hwnd, full, 2, 1, "EXE replacement reuses prepared artwork")
            assert (full_paths, full_times) == (data_paths, data_times)
            bitmap_checks.append(check)
        print("PASS EXE button downloads E1 and restarts with the same R3 data and USER", flush=True)

        assert USER32.SendMessageW(USER32.GetDlgItem(hwnd, RELEASE_LIST), LB_GETCOUNT, 0, 0) == 2
        choose(hwnd, RELEASE_LIST, 0)
        back, hwnd = device.wait("version list restores previously active R0/E0", lambda state:
            state["release"] == 0 and state["executable"] == 0 and state["ready"] and state["update"]["release"] == 3, 600)
        assert not back["requested"] and "local release history" in back["message"], back
        assert back["language"] == "ru" and back["greeting"] != full["greeting"], back
        assert back["clone_ids"] == full["clone_ids"] and back["update"]["replace_executable"], back
        if args.bitmap_cache:
            back_paths, back_times, check = assert_native_bitmaps(device, hwnd, back, 2, 0, "R0 restore reuses original artwork")
            assert (back_paths, back_times) == (russian_paths, russian_times)
            assert all(path.is_file() and path.stat().st_mtime_ns == timestamp
                       for path, timestamp in zip(data_paths, data_times))
            bitmap_checks.append(check)
        print("PASS version list restores local R0/E0; the newer version is offered again", flush=True)

        click(hwnd, EXE_BUTTON)
        combined, hwnd = device.wait("single action applies data and EXE", lambda state:
            state["release"] == 3 and state["executable"] == 1 and state["ready"] and state["update"]["release"] == 3, 600)
        assert ["delta/0/1", "delta/1/2", "delta/2/3"] == combined["requested"][:3], combined
        assert "executable/windows-x64/1" in combined["requested"], combined
        if args.bitmap_cache:
            combined_paths, combined_times, check = assert_native_bitmaps(device, hwnd, combined, 2, 1, "combined update reuses R3 artwork")
            assert (combined_paths, combined_times) == (data_paths, data_times)
            bitmap_checks.append(check)
        print("PASS from R0, one update action applies the forward chain and E1 together", flush=True)

        assert other.preview("independent")["update"]["release"] == 1
        results = {
            "before": before, "partial": partial, "paused": paused, "russian": russian, "data": data, "full": full, "back": back,
            "combined": combined, "alternate": alternate,
            **({"bitmap_checks": bitmap_checks} if args.bitmap_cache else {})}
    finally:
        device.close()

    results["retarget"] = verify_retarget(args)
    (args.run / "results.json").write_text(json.dumps(results, ensure_ascii=False, indent=2), encoding="utf-8")


if __name__ == "__main__":
    main()
