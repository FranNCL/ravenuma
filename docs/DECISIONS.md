# Architecture decisions

| Decision | Rationale |
| --- | --- |
| Preserve the three tools and their individual binary hashes | Publisher enumeration, directed export and interactive browser access expose different firmware service boundaries. Each tool can be rebuilt and tested separately. |
| Select the publisher by its vendor device path and Config Access | A live HII list index can move between boots. The path describes the firmware publisher. The FormSet tools additionally verify a unique GUID in the returned IFR. |
| Limit the FormSet query to one candidate and one export | A size query may also invoke notifications. A fixed 1 MiB buffer bounds the operation and avoids a second export. Oversized or malformed replies stop the query. Exported data is kept in memory. |
| Keep native browser execution separate | `SendForm` exposes interactive firmware behavior. A valid initial page and a successful return convey no write protection. |
| Use native mocks and synthetic OVMF fixtures as distinct evidence | Mocks cover local errors and malformed structures. OVMF tests real standard services alongside synthetic publishers, callbacks and guard slots. The Lenovo uses a different implementation. |
| Validate the effect from Linux after a normal reboot | Firmware selections, persistent settings and the reservation actually applied during platform initialization are separate observations. |
| Keep the curated source tree and the experimental binary kit separate | Preserve the historical references in the private project. Distribute reviewed source files and synthetic test fixtures separately from the three exact historical EFI builds and user guides. |
