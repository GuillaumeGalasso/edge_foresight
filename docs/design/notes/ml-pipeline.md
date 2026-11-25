# Design note — ML pipeline and datasets

| | |
|---|---|
| **Status** | Draft — refined when the first dataset is recorded |
| **Requirements** | SYS-ML-001 to SYS-ML-010, SYS-FUNC-010 to SYS-FUNC-014 |
| **Decisions** | ADR-0002 (ports and adapters, inference engines), ADR-0004 (model artifacts) |
| **Architecture** | [Data view](../architecture.md#8-data-view) |

## Pipeline

```mermaid
flowchart TB
    subgraph data["Data"]
        direction LR
        rec["Recording<br/>accelerometer data"] --> ds["Datasets<br/>versioned by hash"]
    end
    subgraph model["Model"]
        direction LR
        tr["Training<br/>float model"] --> q["Quantization<br/>int8"] --> comp["Compilation per target<br/>Neutron, Vela, CPU"]
    end
    subgraph release["Release"]
        direction LR
        ev["Evaluation<br/>gates and reports"] --> pkg["Packaging<br/>model artifact"]
    end
    data --> model --> release

    classDef default fill:#FFFFFF,stroke:#6B7280,color:#1F2937
    style data fill:#FFF3CF,stroke:#D9B44A,color:#1F2937
    style model fill:#DCEBFA,stroke:#7AA7D6,color:#1F2937
    style release fill:#E2F3DF,stroke:#7DB876,color:#1F2937
```

## Datasets

| Set | Use | Rule |
|---|---|---|
| Train / validation | Training and tuning | Versioned by content hash |
| Test | Release gate (recall, false alarms) | Frozen once defined |
| Reference vectors | Cross-target consistency (simulation vs NPU) | Frozen, small, in the repository |
| Drift | Robustness report, non-blocking | Different mounting or operating conditions |

Each dataset has a data sheet: acquisition setup, operating conditions, how anomalies were produced, labelling method, class balance and licence.

**Open point — versioning tool.** Git LFS, DVC, or a hash manifest in Git with the files as release assets. Chosen when the first dataset is recorded, according to its size. The choice is cheap to change, so it is recorded here rather than in an ADR; the dataset hash is recorded in the model metadata whatever the tool (SYS-ML-001).

## Evaluation

| Check | Threshold | Blocking |
|---|---|---|
| Recall on the test set | [TBD-03] | Yes |
| False alarm rate on the test set | [TBD-09] | Yes |
| Float vs int8 degradation | [TBD-04] | Yes |
| Simulation vs NPU outputs on reference vectors | [TBD-06] | Yes |
| ML detector vs baseline detector | Reported | No |
| Drift dataset | Reported | No |
| Training reproducibility | [TBD-05] | Checked when data or training code change |
