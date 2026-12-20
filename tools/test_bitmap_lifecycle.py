"""Process acceptance for opt-in install-file placement and prepared BMP delivery."""
import argparse
import json
import os
from pathlib import Path
import subprocess


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--bin", required=True, type=Path)
    parser.add_argument("--run", required=True, type=Path)
    parser.add_argument("--app", default="lifecycle-artwork")
    args = parser.parse_args()
    binary, run = args.bin.resolve(), args.run.resolve()
    if run.exists():
        raise SystemExit("Use a new run directory; retained evidence is never replaced.")
    run.mkdir(parents=True)
    suffix = ".exe" if os.name == "nt" else ""
    platform = "windows-x64" if os.name == "nt" else "linux-x64"
    store = run / "store"
    checks = []
    serial = 0

    def execute(name, arguments, expected=0):
        nonlocal serial
        serial += 1
        result = subprocess.run([str(binary / (name + suffix)), *map(str, arguments)],
                                capture_output=True, encoding="utf-8", errors="replace", timeout=180)
        (run / f"process-{serial}.log").write_text(result.stdout + result.stderr, encoding="utf-8")
        assert result.returncode == expected, (name, result.returncode, result.stdout[-1200:], result.stderr[-1200:])
        return result

    def check(name, condition):
        assert condition, name
        checks.append(name)
        print("PASS", name, flush=True)

    publish = ["publish", "--out", store, "--app", args.app, "--through", "3",
               f"--{platform}-launcher", binary / ("update_lab_launcher" + suffix)]
    for revision in (0, 1, 2):
        publish += [f"--{platform}-e{revision}", binary / (f"update_lab_e{revision}" + suffix)]
        if revision < 2:
            publish += [f"--{platform}-e{revision}-bitmap-cache", binary / (f"update_lab_bitmap_cache_e{revision}" + suffix)]
    execute("update_lab_pack", publish)
    images = store / "apps" / ("app-" + args.app) / "images"
    profile, install = run / "profile", run / "installation"

    def launch(*arguments, expected=0, offline=False, device="main", image=0, image_root=None, source=None):
        snapshot = run / f"snapshot-{serial + 1}.json"
        p = profile if device == "main" else run / (device + "-profile")
        i = install if device == "main" else run / (device + "-installation")
        command = ["--app", args.app, "--profile", p, "--install", i, "--image", (image_root or images) / f"R{image}",
                   "--headless", "--snapshot-file", snapshot, "--rate", "0"]
        command += ["--no-action"] if offline else ["--store", source or store]
        execute("update_lab_launcher", [*command, *arguments], expected)
        return json.loads(snapshot.read_text(encoding="utf-8"))

    initial = launch()
    bmp0 = Path(initial["bitmap"])
    check("R0 cold image installs matching helper and prepares native BMP", initial["ready"] and
          initial["release"] == 0 and bmp0.read_bytes()[:2] == b"BM" and
          (install / "slots" / "E0" / ("update_lab_bitmap_cache" + suffix)).is_file())
    first_stamp = bmp0.stat().st_mtime_ns
    russian = launch("--language", "ru")
    check("optional Russian graph prepares and publishes its own bitmap", russian["language"] == "ru" and
          Path(russian["localized_bitmap"]).is_file() and russian["bitmap"] == str(bmp0))
    english = launch("--language", "en")
    check("inactive installed locale does not display its artwork", english["language"] == "en" and not english["localized_bitmap"])
    r1 = launch("--release", "1", "--data-only")
    check("unchanged image revision reuses prepared bitmap", r1["release"] == 1 and r1["bitmap"] == str(bmp0) and
          bmp0.stat().st_mtime_ns == first_stamp)
    r2 = launch("--release", "2", "--data-only")
    check("changed image revision prepares a separate bitmap", r2["release"] == 2 and r2["bitmap"] != str(bmp0) and
          Path(r2["bitmap"]).is_file() and bmp0.is_file())
    r3 = launch("--release", "3")
    check("candidate E1 helper prepares before executable activation", r3["release"] == 3 and r3["executable"] == 1 and
          (install / "slots" / "E1" / ("update_lab_bitmap_cache" + suffix)).is_file())
    r3ru = launch("--language", "ru")
    check("Russian revised bitmap follows native direct image reference", r3ru["language"] == "ru" and
          r3ru["localized_bitmap"] != russian["localized_bitmap"] and Path(r3ru["localized_bitmap"]).is_file())
    for path in (Path(r3ru["bitmap"]), Path(r3ru["localized_bitmap"])):
        assert path.resolve().is_relative_to(profile.resolve())
        path.unlink()
    repaired = launch(offline=True)
    check("offline cold boot regenerates missing derived BMPs", repaired["ready"] and
          Path(repaired["bitmap"]).is_file() and Path(repaired["localized_bitmap"]).is_file())
    rollback = launch("--broken", expected=3)
    check("bad executable rollback restores image and matching old helper", rollback["release"] == 3 and
          rollback["executable"] == 1 and rollback["ready"] and rollback["phase"] == "rolled-back")
    restored_r1 = launch("--release", "1", source=run / "no-service")
    check("retained images restore offline and reuse the original JPEG-derived artwork",
          restored_r1["release"] == 1 and restored_r1["executable"] == 0 and restored_r1["ready"] and
          restored_r1["bitmap"] == str(bmp0) and not restored_r1["requested"] and
          bmp0.stat().st_mtime_ns == first_stamp)
    full = launch(offline=True, device="offline-full-r3", image=3)
    check("offline R3 full image installs matching E1 helper", full["ready"] and full["release"] == 3 and full["executable"] == 1)
    image_helper = images / "R0" / platform / ("update_lab_bitmap_cache" + suffix)
    hidden_helper = image_helper.with_suffix(image_helper.suffix + ".withheld")
    assert image_helper.resolve().is_relative_to(run) and hidden_helper.resolve().is_relative_to(run)
    image_helper.rename(hidden_helper)
    missing_install = run / "missing-helper-installation"
    try:
        failure = execute("update_lab_launcher", ["--app", args.app, "--profile", run / "missing-helper-profile",
                          "--install", missing_install, "--image", images / "R0", "--headless"], expected=1)
        check("split image without helper cannot become a stable installation",
              "required bitmap helper" in failure.stderr and not (missing_install / "installation.bin").exists())
    finally:
        hidden_helper.rename(image_helper)
    launch(device="unhealthy")
    unhealthy = launch("--release", "3", "--suppress-candidate-health", "--health-timeout-ms", "1500",
                       device="unhealthy", expected=3)
    check("unhealthy paired candidate rolls back to E0 with original bitmap", unhealthy["ready"] and
          unhealthy["release"] == 0 and unhealthy["executable"] == 0 and unhealthy["phase"] == "rolled-back")
    legacy_store = run / "legacy-placement-store"
    execute("update_lab_pack", ["publish", "--out", legacy_store, "--app", args.app, "--through", "0",
                               f"--{platform}-e0", binary / ("update_lab_e0" + suffix)])
    mismatch = launch("--store", legacy_store, "--latest", device="placement-mismatch", expected=2)
    check("historical catalog cannot silently replace the new root placement", mismatch["release"] == 0 and
          mismatch["phase"] == "error" and "different application root placement" in mismatch["message"])
    legacy_images = legacy_store / "apps" / ("app-" + args.app) / "images"
    launch(device="legacy-base", image_root=legacy_images, source=legacy_store)
    legacy_profile = run / "legacy-base-profile"
    missing = legacy_profile / "local/packages-lzma1/supply/0.component"
    withheld = missing.with_suffix(".withheld")
    assert missing.resolve().is_relative_to(legacy_profile.resolve()) and withheld.resolve().is_relative_to(legacy_profile.resolve())
    missing.rename(withheld)
    restored = launch(device="legacy-base", image_root=legacy_images, source=legacy_store)
    check("historical named missing base retains fallback and redownloads", restored["ready"] and
          restored["phase"] == "activated" and restored["greeting"] == "Hello! This is the original content." and missing.is_file())
    launch(device="inactive-replace")
    inactive_install = run / "inactive-replace-installation"
    active_app = inactive_install / "slots/E0" / ("update_lab" + suffix)
    active_before = active_app.read_bytes()
    inactive = inactive_install / "slots/E1"
    inactive.mkdir(parents=True, exist_ok=True)
    (inactive / ("update_lab" + suffix)).write_bytes(b"earlier local E1 application")
    (inactive / ("update_lab_bitmap_cache" + suffix)).write_bytes(b"earlier local E1 helper")
    replaced = launch("--release", "3", device="inactive-replace")
    check("nonidentical inactive E1 pair is replaced without rewriting active E0", replaced["ready"] and
          replaced["executable"] == 1 and replaced["release"] == 3 and active_app.read_bytes() == active_before and
          (inactive / ("update_lab" + suffix)).read_bytes() == (images / "R3" / platform / ("update_lab" + suffix)).read_bytes() and
          (inactive / ("update_lab_bitmap_cache" + suffix)).read_bytes() == (images / "R3" / platform / ("update_lab_bitmap_cache" + suffix)).read_bytes())
    summary = {"passed": len(checks), "checks": checks, "binary": str(binary), "images": str(images)}
    (run / "summary.json").write_text(json.dumps(summary, ensure_ascii=False, indent=2), encoding="utf-8")
    print(json.dumps(summary, ensure_ascii=False), flush=True)


if __name__ == "__main__":
    main()
