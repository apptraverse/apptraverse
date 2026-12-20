"""Process acceptance for device presets, local quality changes, and retained rollback."""
import argparse
import json
import os
from pathlib import Path
import struct
import subprocess


def bitmap_size(state):
    data = Path(state["bitmap"]).read_bytes()
    assert data[:2] == b"BM", state
    width, height = struct.unpack_from("<ii", data, 18)
    return max(width, abs(height))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--bin", required=True, type=Path)
    parser.add_argument("--run", required=True, type=Path)
    args = parser.parse_args()
    binary, run = args.bin.resolve(), args.run.resolve()
    assert not run.exists(), "Use a fresh run directory."
    run.mkdir(parents=True)
    platform = "windows-x64" if os.name == "nt" else "linux-x64"
    suffix = ".exe" if os.name == "nt" else ""
    app = "lifecycle-presets-test"
    store = run / "store"
    images = store / "apps" / ("app-" + app) / "images"
    checks = []
    serial = 0

    def execute(name, arguments, expected=0):
        nonlocal serial
        serial += 1
        command = [str(binary / (name + suffix)), *map(str, arguments)]
        environment = os.environ.copy()
        if os.name != "nt":
            environment.pop("DISPLAY", None)
            environment.pop("WAYLAND_DISPLAY", None)
        result = subprocess.run(command, capture_output=True, encoding="utf-8", errors="replace",
                                timeout=300, env=environment)
        (run / f"process-{serial}.log").write_text(result.stdout + result.stderr, encoding="utf-8")
        assert result.returncode == expected, (command, result.returncode, result.stdout[-1200:], result.stderr[-1200:])

    def launch(device, *arguments, online=False, expected=0):
        snapshot = run / f"view-{serial + 1}.json"
        command = ["--install", run / (device + "-slots"), "--profile", run / (device + "-profile"),
                   "--image", images / "R2", "--app", app, "--headless", "--snapshot-file", snapshot]
        if online:
            command += ["--store", store]
        execute("update_lab_launcher", [*command, *arguments], expected)
        return json.loads(snapshot.read_text(encoding="utf-8"))

    def check(name, condition):
        assert condition, name
        checks.append(name)
        print("PASS", name, flush=True)

    publish = ["publish", "--out", store, "--app", app, "--through", 3, "--device-presets", "true",
               f"--{platform}-launcher", binary / ("update_lab_launcher" + suffix)]
    for revision in (0, 1, 2):
        publish += [f"--{platform}-e{revision}", binary / (f"update_lab_e{revision}" + suffix)]
        if revision < 2:
            publish += [f"--{platform}-e{revision}-bitmap-cache",
                        binary / (f"update_lab_bitmap_cache_e{revision}" + suffix)]
    execute("update_lab_pack", publish)
    r2_variants = images / "R2" / "presets"
    check("R2 publishes separate canonical and prepared texture packages",
          {p.parent.name for p in r2_variants.glob("*/texture.ats")} ==
          {"compact-source", "full-source", "ready-bc1"})

    portable = launch("portable", "--texture-formats", "jpeg", "--texture-budget", "portable",
                      "--texture-max-size", 240, "--texture-quality", "high", "--note", "portable edit")
    prepared = launch("prepared", "--texture-formats", "jpeg,bc1", "--texture-budget", "prepared",
                      "--texture-max-size", 128)
    compact = launch("compact", "--texture-formats", "jpeg", "--texture-budget", "prepared",
                     "--texture-max-size", 96, "--device", "compact-device", "--rate", 123456)
    check("same R2 and E0 install on three profiles without transfer",
          all(view["release"] == 2 and view["executable"] == 0 and view["ready"] and not view["requested"]
              for view in (portable, prepared, compact)))
    check("profiles choose full JPEG, prepared BC1, and compact JPEG fallback",
          [(view["texture_preset"], bitmap_size(view)) for view in (portable, prepared, compact)] ==
          [("full-source", 240), ("ready-bc1", 96), ("compact-source", 96)])

    high_path = Path(portable["bitmap"])
    high_timestamp = high_path.stat().st_mtime_ns
    low = launch("portable", "--texture-formats", "jpeg", "--texture-quality", "low")
    check("local detail changes cache output within the same R2 and requires no transfer",
          low["release"] == 2 and low["texture_preset"] == "full-source" and
          low["texture_resolution"] == bitmap_size(low) == 96 and low["bitmap"] != portable["bitmap"] and
          not low["requested"] and low["clone_ids"] == portable["clone_ids"])
    high = launch("portable", "--texture-formats", "jpeg", "--texture-quality", "high")
    check("returning to a previously prepared size reuses cache bytes",
          high["bitmap"] == portable["bitmap"] and bitmap_size(high) == 240 and
          high_path.stat().st_mtime_ns == high_timestamp and high["note"] == "portable edit")

    assert high_path.resolve().is_relative_to((run / "portable-profile").resolve())
    high_path.unlink()
    demand = launch("portable", "--texture-formats", "jpeg", "--texture-on-demand")
    check("first use recreates a removed local texture asynchronously from installed source",
          demand["ready"] and demand["phase"] == "activated" and demand["message"] == "Local texture ready" and
          demand["bitmap"] == str(high_path) and bitmap_size(demand) == 240 and not demand["requested"])

    jpeg_to_bc1 = launch("compile-bc1", "--texture-formats", "jpeg,bc1", "--texture-budget", "portable",
                         "--texture-max-size", 240, "--texture-quality", "high")
    bc1_preview = Path(jpeg_to_bc1["bitmap"])
    bc1_output = bc1_preview.with_suffix(".native")
    check("JPEG source compiles to a typed local BC1 cache with its own preview",
          jpeg_to_bc1["texture_preset"] == "full-source" and bitmap_size(jpeg_to_bc1) == 240 and
          "-out1-" in bc1_output.name and bc1_output.is_file() and bc1_output.stat().st_size > 0)
    for asset in (bc1_preview, bc1_output):
        assert asset.resolve().is_relative_to((run / "compile-bc1-profile").resolve())
        asset.unlink()
    bc1_demand = launch("compile-bc1", "--texture-on-demand", "--texture-formats", "jpeg,bc1",
                        "--texture-budget", "portable")
    check("on-demand recompiles removed native BC1 and preview without contacting the service",
          bc1_demand["ready"] and bc1_demand["phase"] == "activated" and bc1_demand["bitmap"] == str(bc1_preview) and
          bc1_output.is_file() and bitmap_size(bc1_demand) == 240 and not bc1_demand["requested"])

    if os.name == "nt":
        switched = launch("prepared", "--texture-formats", "jpeg", "--texture-budget", "portable",
                           "--texture-max-size", 240, "--texture-quality", "high", online=True)
    else:
        offline_adapter = launch("prepared")
        check("without the former adapter an offline install keeps its software preview",
              offline_adapter["ready"] and offline_adapter["texture_preset"] == "ready-bc1" and
              bitmap_size(offline_adapter) == 96 and not offline_adapter["requested"])
        switched = launch("prepared", online=True)
    check("distribution changes preset within R2 with only the selected package",
          switched["release"] == 2 and switched["executable"] == 0 and switched["texture_preset"] == "full-source" and
          switched["texture_resolution"] == bitmap_size(switched) == 240 and
          switched["requested"] == ["texture/2/full-source"])

    upgraded = launch("prepared", "--release", 3, "--texture-formats", "jpeg",
                      "--texture-budget", "portable", online=True)
    check("forward R2 to R3 keeps an unchanged selected texture",
          upgraded["release"] == 3 and upgraded["executable"] == 1 and
          upgraded["texture_preset"] == "full-source" and
          upgraded["requested"] == ["delta/2/3", f"executable/{platform}/1"])
    below = launch("prepared", "--release", 1, expected=2)
    restored = launch("prepared", "--release", 2)
    check("offline restore returns to the retained R2 variant and stops at the install floor",
          below["release"] == 3 and below["phase"] == "error" and not below["requested"] and
          restored["release"] == 2 and restored["executable"] == 0 and
          restored["texture_preset"] == "full-source" and restored["texture_resolution"] == 240 and
          restored["bitmap"] == switched["bitmap"] and not restored["requested"])
    export = run / "portable-user.ats"
    user = launch("portable", "--export", export)
    local_file = run / "compact-profile" / "local" / "user.bin"
    local = local_file.read_bytes()
    transferred = launch("compact", "--import", export)
    reopened = launch("compact")
    check("same-build import carries USER quality and clones, while target LOCAL and preset survive restart",
          all(view["ready"] and view["release"] == 2 and view["executable"] == 0 and
              view["note"] == user["note"] and view["clone_ids"] == user["clone_ids"] and
              view["texture_quality"] == user["texture_quality"] == 3 and view["texture_preset"] == "compact-source" and
              view["texture_resolution"] == 96 and view["device"] == "compact-device" and view["rate"] == 123456
              for view in (transferred, reopened)) and local_file.read_bytes() == local)
    (run / "results.json").write_text(json.dumps({"passed": len(checks), "checks": checks}, indent=2), encoding="utf-8")
    print(f"PASS {len(checks)} preset checks", flush=True)


if __name__ == "__main__":
    main()
