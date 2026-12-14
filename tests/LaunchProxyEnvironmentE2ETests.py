"""Run the real portable launcher with a local probe, no actual T3 or user profile."""
from pathlib import Path
import argparse
import os
import shutil
import subprocess
import tempfile


def check(package, probe, setting, expected, endpoint="127.0.0.1"):
    with tempfile.TemporaryDirectory(prefix="pl-env-") as folder:
        root = Path(folder)
        for extension in ("*.exe", "*.dll"):
            for binary in package.glob(extension):
                shutil.copy2(binary, root)
        (root / "portable.flag").touch()
        target = root / "T3 Code (Beta).exe"
        shutil.copy2(probe, target)
        (root / "ProxyLane.ini").write_text(f"""[options]
lastselected=ProxyEnvTest
language=en-US
[proxy_ProxyEnvTest]
Type=SOCKS5
Host={endpoint}
Port=19080
Transport=PLAIN
HookTCP=1
HookChildProcess=1
HookUDP=0
dnsOpt=1
{setting}
""", encoding="ascii")
        mode = "--check-disabled" if expected == 43 else "--check-launch"
        env = dict(os.environ, HTTPS_PROXY="original", PL_ENV_CHECK="路径=a=b")
        result = subprocess.run(
            [str(root / "ProxyLane64.exe"), "--auto", "--profile", "ProxyEnvTest",
             "--wait-exit", "--run", str(target), "--", mode],
            cwd=root, env=env, timeout=45, creationflags=subprocess.CREATE_NO_WINDOW)
        assert result.returncode == expected, (setting, endpoint, result.returncode, expected)
        print("PASS:", setting or "legacy profile", endpoint, "exit", result.returncode, flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--bin", type=Path, required=True)
    parser.add_argument("--probe", type=Path, required=True)
    args = parser.parse_args()
    check(args.bin, args.probe, "", 43)
    check(args.bin, args.probe, "SyncProxyEnv=1", 42)
    check(args.bin, args.probe, "SyncProxyEnv=0", 43)
    check(args.bin, args.probe, "SyncProxyEnv=1", 4, endpoint="192.0.2.1")
