# Design note — Model lifecycle

| | |
|---|---|
| **Status** | Draft — header fixed with the first model, signature and update added with the security features |
| **Requirements** | SYS-ML-001, SYS-ML-009, SYS-FUNC-031, SYS-FUNC-033, SYS-SEC-012 |
| **Decisions** | ADR-0004 (model artifacts, storage and update) |
| **Architecture** | [Data view](../architecture.md#8-data-view) |

## Artifact layout

```
+--------------------------------------------------------------+
| header: magic, format version, model version, target,        |
|         input shape, feature-set version, payload size,      |
|         payload SHA-256                                      |
+--------------------------------------------------------------+
| payload: compiled model (Neutron / Vela / TFLM)              |
+--------------------------------------------------------------+
| signature: over header + payload                             |
+--------------------------------------------------------------+
```

| Field | Purpose |
|---|---|
| Magic, format version | Recognise the artifact and its layout |
| Model version | Traceability, anti-rollback |
| Target | Reject an artifact compiled for another NPU or runtime |
| Input shape, feature-set version | Compatibility with the firmware feature extraction |
| Payload size and SHA-256 | Integrity check, also before signatures are available |

## Variants

- **Built-in:** the artifact is linked into the firmware image; no model slot.
- **Slot:** the artifact lives in its own flash slot (active and staged), and is updated without a firmware update.

## Update flow

```mermaid
sequenceDiagram
    autonumber
    participant M as Maintainer
    participant G as Device manager
    participant MS as Model store
    participant P as Crypto service
    participant D as Detector
    M->>G: upload artifact to staged slot
    G->>MS: request activation
    MS->>P: verify signature
    P-->>MS: result
    MS->>MS: check version, target, input shape, feature set
    alt all checks pass
        MS->>D: switch to the new model
        D-->>MS: reference vectors OK
    else a check fails
        MS->>MS: keep previous model, log security event
    end
```

## Lifecycle

1. Produced and signed by the training pipeline (signing key off-device).
2. Verified by the CI: metrics gates, cross-target consistency.
3. Delivered with a release, built-in or as a separate artifact.
4. Activated on the device only after all checks pass; the previous model stays available.
