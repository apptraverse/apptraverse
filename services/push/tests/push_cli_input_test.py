"""Exercise actual native CLI input, not a parser stub. No input bytes are logged."""
import os
import pathlib
import subprocess
import sys
import tempfile

executable = pathlib.Path(sys.argv[1]).resolve(strict=True)
with tempfile.TemporaryDirectory(prefix="apptraverse-push-input-") as temporary:
    secret = b'{"private_key":"ISOLATED_PRIVATE_INPUT_NEVER_PRINTED"}'
    path = pathlib.Path(temporary) / "credential.json"
    path.write_bytes(secret)
    path.chmod(0o600)
    def run(*args, stdin=None):
        result = subprocess.run([str(executable), *args], input=stdin,
                                capture_output=True, timeout=10)
        result.stdout = result.stdout.replace(b"\r\n", b"\n")
        return result
    result = run("--operation", "check-input", "--input-file", str(path))
    assert result.returncode == 0 and result.stdout.strip() == b"INPUT_READ_PASS"
    assert not result.stderr
    result = run("--operation", "check-input", "--input-stdin", stdin=secret)
    assert result.returncode == 0 and result.stdout.strip() == b"INPUT_READ_PASS"
    assert not result.stderr
    if os.name != "nt":
        path.chmod(0o644)
        result = run("--operation", "check-input", "--input-file", str(path))
        assert result.returncode == 3
        assert secret not in result.stdout + result.stderr
        assert b"private_key" not in result.stdout + result.stderr
    result = run("--help")
    assert result.returncode == 0 and b"wake" in result.stdout and b"--document" in result.stdout
    for operation in ("register", "remove", "wake"):
        assert run("--operation", operation).returncode == 2
    profile = pathlib.Path(temporary) / "device"
    (profile / "sdk").mkdir(parents=True)
    (profile / "ui").mkdir()
    (profile / "replica").mkdir()
    (profile / "replica/user.bin").write_bytes(b"existing-device-marker")
    assert run("--operation", "check-profile", "--profile", str(profile)).returncode == 2
    for identity, expected in (("gui", "shared-node-editor"), ("headless", "shared-editor"), ("operator", "shared-editor-push-cli")):
        result = run("--operation", "check-profile", "--profile", str(profile), "--identity", identity)
        assert result.returncode == 0 and f"client={expected}\n".encode() in result.stdout
        assert f"sdk={str(profile / 'sdk').replace(chr(92), '/')}\n".encode() in result.stdout
    for child in ("sdk", "ui"):
        assert run("--operation", "check-profile", "--profile", str(profile / child), "--identity", "gui").returncode == 2
    assert run("--operation", "check-profile", "--profile", str(profile), "--identity", "arbitrary-client").returncode == 2
    legacy = pathlib.Path(temporary) / "legacy-operator"
    result = run("--operation", "check-profile", "--profile", str(legacy))
    assert result.returncode == 0 and b"client=shared-editor-push-cli\n" in result.stdout
    lock = profile / "editor-session.lock"
    if os.name == "nt":
        import ctypes
        kernel = ctypes.WinDLL("kernel32", use_last_error=True)
        kernel.CreateFileW.restype = ctypes.c_void_p
        kernel.CreateFileW.argtypes = [ctypes.c_wchar_p, ctypes.c_ulong, ctypes.c_ulong,
                                      ctypes.c_void_p, ctypes.c_ulong, ctypes.c_ulong, ctypes.c_void_p]
        handle = kernel.CreateFileW(str(lock), 0xC0000000, 0, None, 4, 0x80, None)
        assert handle not in (None, ctypes.c_void_p(-1).value)
        try:
            assert run("--operation", "check-profile", "--profile", str(profile), "--identity", "gui").returncode == 3
        finally:
            kernel.CloseHandle(ctypes.c_void_p(handle))
    else:
        import fcntl
        with lock.open("a+b") as handle:
            fcntl.flock(handle, fcntl.LOCK_EX | fcntl.LOCK_NB)
            assert run("--operation", "check-profile", "--profile", str(profile), "--identity", "gui").returncode == 3
print("PASS native push CLI private input, explicit identity/client/SDK path, legacy operator and second-writer rejection")
