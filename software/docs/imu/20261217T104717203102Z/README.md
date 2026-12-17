# U2 calibration on the SF32LB525 development board

Recorded on 2026-12-17 in session `20261217T104717203102Z`. The fitted part
is an LSM6DSV at I²C1 address `0x6A`. These values belong to the individual
board that was measured. The part ID `0x70` identifies the device type only.

## Using the record

Keep [calibration.json](calibration.json) at its original precision. The
arrays follow the sensor's X, Y, Z axes, before any board remapping.
The original firmware converted each axis to integer mg or mdps with
rounding to nearest, ties away from zero. The test used ±2 g, ±250 °/s,
60 Hz high-performance mode and 10 Hz shell output. Apply once per axis.

```text
corrected_mg   = (raw_mg - accel_bias_mg) * accel_gain
corrected_mdps = raw_mdps - gyro_bias_mdps
```

The gyro correction removes zero-rate bias only. No known-rate turntable
measurement, cross-axis model or temperature compensation is included.

## Evidence

[samples.csv](samples.csv) contains all 300 accepted samples and their
corrected values before final integer rounding. In each of six stationary
positions the first 40 readings were used for fitting and the remaining
10 for validation. USB reconnected between some positions. Interpret
timestamps within a position.

The reference magnitude was 1,000 mg. The maximum absolute error of the
corrected mean acceleration magnitude over the six validation groups was
0.297 mg. The largest magnitude of a corrected mean stationary gyro
vector was 0.265 °/s. These checks measure repeatability under the capture
conditions. Absolute accuracy requires a separate reference.

## Recovery

This directory is independent of the SDK, build trees and Robot logs.
Keep it intact when cleaning or rebuilding. Restore this entire dated
directory from Git or the backup archive if necessary. Preserve future
measurements in a new directory so earlier records remain recoverable.
