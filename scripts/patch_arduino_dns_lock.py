"""Back-port arduino-esp32 3.3.13's DNS cache lock to the 3.3.11 framework.

NetworkManager::hostByName() clears lwIP's DNS cache without the TCP/IP core lock, so with
CONFIG_LWIP_CHECK_THREAD_SAFETY the first lookup after the IP address changes can restart the
device, as in KOReader sync. Fixed upstream in
https://github.com/espressif/arduino-esp32/pull/13092. Delete this script once the platform
ships arduino-esp32 3.3.13 or later.
"""
from pathlib import Path

OLD_INCLUDE = '#include "lwip/dns.h"\n'
NEW_INCLUDE = OLD_INCLUDE + "#if CONFIG_LWIP_TCPIP_CORE_LOCKING\n#include \"lwip/priv/tcpip_priv.h\"\n#endif\n"
OLD_CLEAR = "    dns_clear_cache();\n"
NEW_CLEAR = """#if CONFIG_LWIP_TCPIP_CORE_LOCKING
    bool locked = false;
    if (!sys_thread_tcpip(LWIP_CORE_LOCK_QUERY_HOLDER)) {
      LOCK_TCPIP_CORE();
      locked = true;
    }
#endif
    dns_clear_cache();
#if CONFIG_LWIP_TCPIP_CORE_LOCKING
    if (locked) {
      UNLOCK_TCPIP_CORE();
    }
#endif
"""


def patch(path: Path) -> None:
    source = path.read_text(encoding="utf-8")
    if "LWIP_CORE_LOCK_QUERY_HOLDER" in source:
        return
    if source.count(OLD_INCLUDE) != 1 or source.count(OLD_CLEAR) != 1:
        raise RuntimeError(f"Unsupported NetworkManager.cpp: {path}")
    path.write_text(source.replace(OLD_INCLUDE, NEW_INCLUDE).replace(OLD_CLEAR, NEW_CLEAR), encoding="utf-8")


Import("env")  # noqa: F821 -- provided by PlatformIO
framework = Path(env.PioPlatform().get_package_dir("framework-arduinoespressif32"))  # noqa: F821
patch(framework / "libraries" / "Network" / "src" / "NetworkManager.cpp")
