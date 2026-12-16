# Reference records

First detection records of the firmware on the normal (`normal.txt`, 20 records) and
anomaly (`anomaly.txt`, 10 records) recordings, compared line by line by the integration
tests. The replay is deterministic, so any difference is a change of the processing.

- The anomaly score (1787) is checked by hand against the recording: 35.7 mg RMS on Y
  (`tests/data/anomaly.csv`) over a threshold of 20 mg.
- After an intended change of the processing (features, detector, model), regenerate them
  from the firmware built with the recording, review the difference, and commit it with the
  change that explains it:

```bash
zephyr.exe --stop_at=13 -no-rt | grep "^detection " | head -20 > golden/normal.txt
```
