# EdgeForesight — Threat Model

| | |
|---|---|
| **Status** | Draft v0.1 — for review |
| **Method** | STRIDE, per entry point and asset |
| **Requirements** | SYS-SEC-001 (this document), SYS-SEC-002, SYS-SEC-010 … SYS-SEC-022 |
| **Architecture** | [Security](../design/architecture.md#93-security) |

### Revision history <!-- omit from toc -->

**v0.1 — 2026-11-26**

First version of the threat model:

- assets, trust boundaries and entry points of the device, the gateway, the training pipeline and the development chain
- STRIDE analysis with mitigations, linked to requirements
- assumptions, out-of-scope threats and accepted residual risks

---

## 1. Scope and assumptions

The threat model covers the sensor device, the gateway, their update and communication interfaces, the training pipeline and the development chain (repository, CI, hardware tests). It is reviewed at each milestone.

Assumptions:

- the attacker can reach the network links of the device and of the gateway, and can send update packages to them;
- the attacker can open pull requests on the public repository;
- the maintainer's machine, the training pipeline that runs on it and the signing keys stored off-device are trusted;
- physical access to a device is treated as a full compromise: the debug and programming ports are disabled by configuration only, never locked permanently (see section 5);
- invasive hardware attacks (decapping, fault injection, side channels) are out of scope.

## 2. Assets

| Asset | Why it matters |
|---|---|
| Device firmware | Controls the device; a modified firmware defeats every other measure |
| Gateway image | Relays every result to the upper layer; a modified image can alter or leak them |
| Model artifact | A modified or wrong model produces false detections without any visible failure |
| Device keys | Authenticate the device and protect its communications |
| Signing keys (off-device) | Whoever holds them can produce firmware and models accepted by every device |
| Detection results and health | Reveal the condition of the monitored equipment; their integrity drives maintenance decisions |
| Datasets | Corrupted data produces a biased model |
| CI artifacts | Binaries and test scripts executed on the maintainer's machine during hardware tests |

## 3. Trust boundaries and entry points

```mermaid
flowchart TB
    subgraph untrusted["Untrusted"]
        net["Network"]
        upd["Update packages"]
        phys["Debug and programming ports"]
        pr["Pull requests"]
    end
    subgraph device["Device"]
        app["Application partition"]
        sec["Secure partition<br/>keys, crypto service"]
        boot["Bootloader"]
    end
    subgraph gateway["Gateway"]
        gwapp["Relay and agent"]
        gwboot["Verified boot<br/>integrity-checked file system"]
        gwadm["Administration"]
    end
    subgraph trusted["Maintainer side, trusted"]
        maint["Maintainer machine<br/>training, hardware tests"]
        keys["Signing keys<br/>off-device"]
    end
    ci["CI"]

    net -- "E1 messages, commands" --> app
    upd -- "E2 firmware" --> boot
    upd -- "E3 model" --> app
    phys -- "E4 debug, ISP" --> device
    pr -- "E5 code changes" --> ci
    ci -- "E6 artifacts" --> maint
    maint -- "E7 model artifacts" --> ci
    net -- "E8 traffic" --> gwapp
    upd -- "E9 gateway image" --> gwboot
    net -- "E10 remote admin" --> gwadm
    app -- "crypto API only" --> sec
    keys -. "signs" .-> upd

    classDef default fill:#FFFFFF,stroke:#6B7280,color:#1F2937
    style untrusted fill:#FBE3E1,stroke:#D98880,color:#1F2937
    style device fill:#DCEBFA,stroke:#7AA7D6,color:#1F2937
    style gateway fill:#D9F2EE,stroke:#6DB8AC,color:#1F2937
    style trusted fill:#ECE6F7,stroke:#9D88C7,color:#1F2937
    classDef secnode fill:#E2F3DF,stroke:#7DB876,color:#1F2937
    class sec,boot,keys,gwboot secnode
```

| Entry point | Description |
|---|---|
| E1 | Network link between the device and the upper layer or the gateway |
| E2 | Firmware update packages |
| E3 | Model update packages |
| E4 | Debug port and in-system programming (ISP) mode of the microcontroller |
| E5 | Pull requests and changes to the repository |
| E6 | CI artifacts downloaded for hardware tests |
| E7 | Model artifacts produced by the training pipeline |
| E8 | Network traffic relayed by the gateway |
| E9 | Gateway image updates |
| E10 | Remote administration of the gateway |

## 4. Threats and mitigations

### 4.1 Device

| ID | Entry | STRIDE | Threat | Mitigation | Requirements |
|---|---|---|---|---|---|
| T1 | E1 | Spoofing | A fake upper layer sends remote management commands | Authentication of commands | SYS-SEC-015 |
| T2 | E1 | Tampering | Detection results are modified in transit | Integrity protection of messages | SYS-SEC-015 |
| T3 | E1 | Tampering | Old messages are replayed | Anti-replay protection | SYS-SEC-015 |
| T4 | E1 | Information disclosure | Detection results reveal the state of the equipment | Encryption of communications | SYS-SEC-019 |
| T5 | E1 | Denial of service | The link is flooded or cut | Detection continues, queue bounded, drops counted, automatic reconnection | SYS-FUNC-022 |
| T6 | E1, E3 | Elevation of privilege | A malformed message or model corrupts memory and executes code | Format and bounds checked before use, malformed input rejected and counted, signature verified before parsing, fuzzing of parsers | SYS-SEC-022 |
| T7 | E2 | Tampering | A modified firmware is installed | Bootloader verifies the signature before execution | SYS-SEC-010 |
| T8 | E2 | Tampering | An older firmware with known flaws is reinstalled | Anti-rollback | SYS-SEC-011 |
| T9 | E3 | Tampering | A modified or older model is activated | Separate signature, version check, previous model kept on failure | SYS-SEC-012 |
| T10 | E3 | Denial of service | An incompatible model breaks the detection | Compatibility check before activation | SYS-FUNC-033 |
| T11 | E4 | Elevation of privilege | Debug access or ISP reads memory or reflashes the device | Debug port disabled in the production configuration; residual risk accepted (section 5) | SYS-SEC-014 |
| T12 | E1, E4 | Information disclosure | Device keys are extracted | Keys in hardware-protected storage, used only through the secure partition | SYS-SEC-013 |
| T13 | — | Repudiation | A security event goes unnoticed or cannot be traced afterwards | Security events logged with a timestamp | SYS-SEC-016 |

### 4.2 Gateway

| ID | Entry | STRIDE | Threat | Mitigation | Requirements |
|---|---|---|---|---|---|
| T14 | E9 | Tampering | A modified gateway image or file system is run | Only signed images booted, root file system integrity checked at run time | SYS-SEC-020 |
| T15 | E10 | Elevation of privilege | An attacker logs in to the gateway | Key-based authentication only, no default credentials, debug console disabled in production | SYS-SEC-014 |
| T16 | E8 | Tampering, information disclosure | The gateway alters or leaks the relayed results | End-to-end protection between the device and the upper layer, so the gateway relays without being trusted | SYS-SEC-015, SYS-SEC-019 |

### 4.3 Development chain and training

| ID | Entry | STRIDE | Threat | Mitigation | Requirements |
|---|---|---|---|---|---|
| T17 | E5 | Tampering | A malicious change is merged | Review of every pull request, CI required before merge, minimal workflow permissions, third-party actions pinned by SHA | SYS-CON-012 |
| T18 | E5 | Information disclosure | A secret is committed to the repository | Secret scanning on every push; secrets never stored in the repository | SYS-SEC-002 |
| T19 | E6 | Elevation of privilege | Code from a pull request executes on the maintainer's machine | Pull model: the CI never reaches the machine; hardware tests started by the maintainer, only on reviewed commits | SYS-CON-018 |
| T20 | E6 | Tampering | Artifacts are replaced between the CI and the maintainer's machine | Provenance attestation verified before flashing | SYS-CON-013 |
| T21 | E7 | Tampering | A poisoned dataset or a modified model enters the release | Datasets versioned by hash, evaluation gates, model traceable to its data and code | SYS-ML-001, SYS-ML-003, SYS-ML-004 |
| T22 | — | Tampering | A vulnerable dependency is shipped | SBOM and vulnerability scan for every release | SYS-SEC-017 |
| T23 | — | Spoofing | Signing keys are stolen | Keys stored off-device and out of the CI; rotation and revocation documented | SYS-SEC-021 |

## 5. Residual risks and gaps

| Risk | Reason | Treatment |
|---|---|---|
| Physical access is a full compromise: reflash through ISP, reset of the anti-rollback counter | No irreversible provisioning (fuses, debug lock), so that anyone can reproduce the project on a standard board | Accepted, documented in the IEC 62443-4-2 mapping |
| The bootloader is not verified by a hardware root of trust | Same reason | Accepted, documented in the IEC 62443-4-2 mapping (SYS-SEC-018) |
| Hardware key storage may require irreversible provisioning | To be confirmed (TBC-02) | Fallback: protected storage of the secure partition, documented as a gap |
| No role-based access control, no tamper-protected audit log | Out of scope of the project | Accepted, documented in the IEC 62443-4-2 mapping |
