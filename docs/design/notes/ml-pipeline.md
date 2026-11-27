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
        fe["Feature extraction<br/>same code as the device"] --> tr["Training<br/>float model"] --> q["Quantization<br/>int8"]
    end
    subgraph release["Release"]
        direction LR
        comp["Compilation per target<br/>Neutron, Vela, CPU"] --> ev["Evaluation<br/>gates and reports"] --> pkg["Packaging<br/>model artifact"]
    end
    data --> model --> release

    classDef default fill:#FFFFFF,stroke:#6B7280,color:#1F2937
    style data fill:#FFF3CF,stroke:#D9B44A,color:#1F2937
    style model fill:#DCEBFA,stroke:#7AA7D6,color:#1F2937
    style release fill:#E2F3DF,stroke:#7DB876,color:#1F2937
```

**One feature implementation.** Features are computed by the portable core code on the device and, through a Python binding of the same code, in the training pipeline. A second implementation in Python would drift silently from the device; the reference vectors check that both paths agree.

## Datasets

| Set | Use | Rule |
|---|---|---|
| Train / validation | Training and tuning | Versioned by content hash |
| Test | Release gate (recall, false alarms) | Frozen once defined |
| Reference vectors | Consistency of features (training vs device) and of model outputs (simulation vs NPU) | Frozen, small, in the repository |
| Drift | Robustness report, non-blocking | Different mounting or operating conditions |

**Split by recording.** Train, validation and test sets are split by recording, never by window: overlapping windows of one recording on both sides of a split inflate the metrics. The test set contains both normal and anomaly recordings.

Each dataset has a data sheet: acquisition setup, operating conditions, how anomalies were produced, labelling method, class balance and licence.

**Dataset file format.** The same files are used for training and for replay in simulation:

- one CSV file per recording, with a header line `seq,x,y,z`, compressed (`.csv.gz`) for long recordings
- one sample per line: sequence number, then acceleration on the three axes in milli-g (signed integers); a gap in `seq` marks lost samples
- a companion file `<recording>.json` with: schema version, sensor and serial number, output data rate, measurement range, date, mounting, operating conditions (speed, load), label (normal or anomaly) and anomaly type

**Open point — sample resolution.** Milli-g integers match the bring-up accelerometer (about 1 mg per step) but discard about 4 bits of the vibration sensor (about 0.06 mg per step), whose signals are often small. Alternative: raw sensor counts in the CSV and the scale factor in the JSON, converted by the replay adapter. Decided before the first vibration dataset is recorded (TBC-01); the sensor port contract follows the decision.

**Data volume.** One minute at the vibration sensor rate is about 1.6 million lines, about 30 MB of uncompressed CSV; the volume drives the choice of versioning tool below.

**Open point — versioning tool.** Git LFS, DVC, or a hash manifest in Git with the files as release assets. Chosen when the first dataset is recorded, according to its size. The choice is cheap to change, so it is recorded here rather than in an ADR; the dataset hash is recorded in the model metadata whatever the tool (SYS-ML-001).

## Evaluation

| Check | Threshold | Blocking |
|---|---|---|
| Recall on the test set | [TBD-03] | Yes |
| False alarm rate on the test set | [TBD-09] | Yes |
| Float vs int8 degradation | [TBD-04] | Yes |
| Features: training implementation vs device implementation on reference vectors | Bit-exact, or tolerance fixed with the feature set | Yes |
| Simulation vs NPU outputs on reference vectors | [TBD-06] | Yes |
| ML detector vs baseline detector | Reported | No |
| Drift dataset | Reported | No |
| Training reproducibility | [TBD-05] | Checked when data or training code change |
