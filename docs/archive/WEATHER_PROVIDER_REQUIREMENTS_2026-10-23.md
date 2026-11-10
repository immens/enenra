# Weather-provider requirements

Completed: 2026-10-23. Task: `REQ-WEATHER-PROVIDERS-01`.
Requirements: `WTHR-001` through `019`, `TEST-007`; decision: `DEC-195`; SRS version: 0.123.

## Scope and result

Recorded the owner's common weather contract, manual provider selection and three maintained adapters:
Open-Meteo, WeatherAPI.com and Yandex Weather for Smart Home. Added independent field availability,
normalized units/conditions, true time/period semantics, distinct precipitation probabilities, profile
capabilities/policy, isolated credentials and bounded worker/cache/switching behavior.

Operational retention serves the station and its local presentation, without
proxying, archiving or onward redistribution. Yandex's general cache wording is not treated as a concluded
prohibition or adapter-development blocker; its applicability and branding remain a public-distribution
review under `WTHR-012`.

The [provider contract note](../research/WEATHER_PROVIDER_CONTRACT.md) records current official sources,
six other providers, implementation gaps and acceptance tests. Architecture and Web API
separate the planned changes from the existing Open-Meteo response format.

## Assessment and boundaries

The review involved no live provider requests, new accounts, credentials or changes to the station.
It grants no license or commercial service access. Review the pinned SDK and registry components
before implementation.

`DEPENDENCY-REVIEW-02` has been overdue since 2026-10-05. Complete it before changing weather code.

## Validation and context review

- `./tools/check.sh quick` passed, including all 38 host tests and repository policy checks. The first
  sandboxed run failed the existing loopback `bind()` test in `web_transport_test`; the same unchanged
  checked-in command passed with the narrow host permission required for that socket operation.
- `./tools/check-context.sh audit` and `git diff --check` passed. All 19 weather requirement IDs are
  unique and ordered. Each of the six stages lists requirements, dependencies and tests.
- The audit found no duplicate paragraphs across documents.

## Handoff

After `DEPENDENCY-REVIEW-02`, start `WEATHER-CONTRACT-01`, then provider selection, the WeatherAPI
and Yandex adapters and shared conformance tests. Live tests need credentials and connectivity.
Flashing the station requires an explicit owner request.
