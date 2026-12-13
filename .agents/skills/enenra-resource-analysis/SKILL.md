---
name: enenra-resource-analysis
description: Compare Enenra firmware sizes or interpret soak monitor logs for heap, stack, timing and recovery regressions. Use for resource experiments and TEST-020 evidence reviews.
---

# Enenra resource analysis

Use the [snapshot and report commands](../../../CONTRIBUTING.md#build-and-monitor-comparisons).
Start with existing evidence. A snapshot refreshes the ordinary build, so take the baseline before
editing. For archived data use the offline report directly. Keep each experiment's workload, board,
configuration, uptime, sampling interval and duration alongside its evidence.

## Compare like measurements

- Identify both builds by ELF digest. A local build alone cannot identify deployed firmware.
  Check profile warnings and changes in enabled features before attributing a delta to one edit.
- Check that the release image fits each OTA slot (NFR-008). Use archive deltas to locate costs.
  Moving BSS to external RAM can change usable heap without changing image size proportionally.
  Confirm the runtime effect.
- For NFR-009 relate stack minima to each task's peak paths. Compare free internal heap and the
  largest free block with required allocations. The legacy API headroom flag has no acceptance
  role. Check missing samples, unobserved tasks and the largest gap. The SDK can sum regional
  lows reached at different times. An interval sample can miss a short TLS allocation. Preserve
  both numbers and the measurement method when they disagree.
- Check whether a change improved the intended metric while preserving deadlines, sensor recovery
  and concurrent service behavior. Report the first failure and subsequent recovery separately.
  MQTT samples cannot prove uninterrupted connectivity. Web diagnostic fetches do not prove a
  successful weather response. See the [connected reserve experiment](../../../docs/WORK_HISTORY.md#touch-fault-and-connected-reserve-follow-up).

## Interpret sustained runs

For TEST-020 reconcile start and end checkpoints with the accepted inventory. Inspect transitions,
counter resets, missing intervals and any reboot against independent evidence. Identify deliberate
faults separately. Check repeated comparable workload cycles before inferring a resource trend.
Consult Q-NFR-011 for unresolved duration and workload. State which NFR-011/016 claims remain open.

When a reproducible finding changes future diagnosis, record the trigger, confirming observation,
disproved explanation if relevant, corrective action and limits once in the project's evidence.
Link recurring lookups from the existing index. Keep a single incident scoped to its tested build.
