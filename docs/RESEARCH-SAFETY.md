# Safety and scope

The physical result belongs to one Lenovo V330-14ARR on InsydeH2O 3ECN38WW. OEM revisions can change the HII publisher, callback behavior, the meaning of settings and early memory initialization. OVMF exercises the applications and selected service boundaries with synthetic packages. It provides no compatibility or recovery proof for InsydeH2O.

| Boundary | What the validation covered |
| --- | --- |
| Application calls | The enumerator resolves protocols, allocates memory, inspects the owner and prints results. The FormSet tool adds one directed export. The viewer also delegates to the native Form Browser2 protocol. The three programs contain no direct firmware flash operation or direct call to write UEFI variables. |
| Indirect effects | Notification or browser callbacks may run inside firmware services. The VM deliberately exercised a synthetic export callback and demonstrated that an open-time browser callback can attempt a UEFI variable write. The instrumented guest denied the test write. Those in-memory guards belong to the fixtures and are absent on the physical Lenovo. |
| Autonomous firmware activity | Boot managers may update boot bookkeeping independently of an EFI application. An unreferenced USB boot entry appeared during a physical trial. Its exact writer was unobserved. |
| Native save | The owner accepted the risk and used the firmware UI. OS measurements confirmed the new reservation after a normal reboot. The experiment did not observe all internal storage writes. |

Keep experimental execution in disposable VMs. The viewer exposes a browser capable of modifying persistent configuration. A successful return from a UEFI service is only that service's result. It cannot establish that every callback was free of side effects, that a save has taken effect after platform initialization, or that restoring a variable will roll back platform configuration.

A bad memory setting could stop the system before POST completes. No end-to-end recovery path was demonstrated. Historical checks of selected UEFI variables are comparison evidence. Their ability to recover the platform or restore APCB is unverified. The separate experimental user guides document the observed physical sequence and its stop conditions. [English](USER-GUIDE.en.md), [Español](USER-GUIDE.es.md).
