<!-- SPDX-License-Identifier: CC-BY-4.0 -->
# Fixtures

Radio fixtures are built programmatically in the C++ suites under `tests/host/`, including the core, Samsung, Tag Watch and signature-expansion tests. No real radio addresses, SSIDs, identifiers or captures are shipped. BLE payloads and Wi-Fi frames are independently generated; the HMAC vector comes from RFC 4231. Experimental family marker strings are test-only and never compiled into the production pack.
