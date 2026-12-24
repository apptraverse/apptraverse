from pathlib import Path
import re
import sys


TEST_NAMES = (
    "StandardRendezvousUsesRegisteredUdpSockets",
    "RendezvousDiscoversEndpointAlongsideLegacyClient",
    "PreparedPunchKeepsItsRouteBeforeLocalGo",
    "StaleAttemptsDoNotStarveAnyRendezvousLane",
    "DualSocketRendezvousAuthenticatesBothOppositeInitiators",
    "RendezvousSeparatesApplications",
    "RendezvousRequiresEncryptedReturnReachabilityAndRejectsReplay",
)


def generate(source: Path, output: Path) -> None:
    # The SDK suite gates these tests together with unrelated LAN tests.
    text = source.read_text(encoding="utf-8")
    text = re.sub(
        r"AE_SUPPORT_P2P && AE_SUPPORT_LAN && AE_SUPPORT_DIRECT_IP && \\\s*AE_SUPPORT_HOLE_PUNCH",
        "AE_SUPPORT_P2P && AE_SUPPORT_HOLE_PUNCH",
        text,
    )
    prefix = text[:text.index("int main() {")]
    calls = "".join(f"  RUN_TEST(test_{name});\n" for name in TEST_NAMES)
    output.write_text(
        prefix + "int main() {\n  UNITY_BEGIN();\n  using namespace ae::test_peer;\n"
        + calls + "  return UNITY_END();\n}\n",
        encoding="utf-8",
    )


if __name__ == "__main__":
    generate(Path(sys.argv[1]) / "tests/test-peer/main.cpp", Path(sys.argv[2]))
