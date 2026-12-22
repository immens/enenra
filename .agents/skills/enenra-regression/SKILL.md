---
name: enenra-regression
description: Reproduce an Enenra regression, isolate the first failing boundary and verify recovery across firmware and its consumers. Use for changed behavior after an update or intermittent failures.
---

# Enenra regression investigation

Identify the last known working case and the failing observation. Match configuration,
inventory and workload. For a live station, compare the running ELF identity with the
intended build. Preserve evidence before any authorized restart.

Trace one affected observation through the relevant [ownership boundaries](../../../docs/ARCHITECTURE.md).
Compare source identity, sample time, quality and freshness where the value changes.
For example, if a reading disappears on Web, check the device row and canonical sample
before investigating the response and rendering. A retained trend can outlive a live
reading. Compare monotonic times only within one boot.

Reproduce the earliest divergence at the smallest controllable boundary. Change one
input and check the symptom, unaffected behavior and recovery when the input returns.
For timing failures, preserve the order of events and observation window. A successful
retry alone cannot establish sustained recovery.

Use the [checks for the affected behavior](../../../CONTRIBUTING.md#required-checks).
Where feasible, run the same regression case before and after the fix and confirm
that it failed for the expected reason. Report the first observed divergence,
the demonstrated cause if known, and any remaining gap between simulation and target.
