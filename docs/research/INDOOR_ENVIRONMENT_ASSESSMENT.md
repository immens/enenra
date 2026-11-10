# Indoor environment assessment and external reference schemes

Status: non-normative research note

Last reviewed: 2026-09-25

Normative product behavior remains in [`../SRS.md`](../SRS.md). This note records the source review,
reasoning, and unresolved choices behind the terminology and external-reference policy; it does not define
thresholds or authorize a standards-conformance claim.

## Executive conclusion

Outdoor AQI methods vary by jurisdiction and publisher. Each specifies pollutants, preprocessing,
averaging periods, thresholds, aggregation, categories and health advice. Indoor guidance covers
exposure, ventilation, comfort and source control over different periods. There is no generally
accepted indoor equivalent.

The station should therefore keep three concepts separate:

1. **Canonical measurements and quality** — readings with units, source, age and the quality
   reported by that source.
2. **Room condition** — the station-owned ordinal `overall_attention` result from independent particulate,
   measured-CO2/ventilation, formaldehyde, VOC/NOx-signal, and comfort domains. It explains its dominant factor and action,
   but is not named AQI, IAQI, GO IAQS, a WHO guideline result, a safety score, or a compliance result.
3. **External reference projection** — an optional additional result calculated only when the exact
   selected scheme can be implemented and identified by publisher, document revision, scope, units, time
   bases, coverage, and calculation rules. This includes both formal indices such as a GO IAQS Score and
   pollutant-specific comparisons such as WHO AQG; it does not replace the station model.

This retains useful immediate guidance without presenting a product-specific combination as an established
health index or guideline result.

## What the reviewed sources establish

| Source | Relevant observation | Consequence for this project |
|---|---|---|
| [GO IAQS Limits](https://goaqs.org/global-open-indoor-air-quality-standards/) | GO AQS states that no single cohesive global IAQ standard exists. It proposes a Starter tier based on PM2.5 and CO2 and an Ultimate tier adding O3, CO, formaldehyde, NO2, and radon. | GO IAQS is one named proposal, not the neutral definition of indoor air quality. The current sensor set cannot represent the Ultimate tier. |
| [GO IAQS Score](https://goaqs.org/global-open-indoor-air-quality-standards/go-iaqs-score/) | The real-time 10-to-0 score has its own rapid-assessment breakpoints and is distinct from the time-averaged Starter/Ultimate reporting limits. | Matching some GO limits does not automatically implement the GO IAQS Score. Limits, score, tier, and reporting semantics must be reviewed separately. |
| [WHO global air-quality guidelines (2021)](https://iris.who.int/handle/10665/345329) | WHO publishes pollutant-specific guideline levels and interim targets with defined averaging periods, including 24-hour and annual particulate values; it does not define one composite indoor AQI. | A WHO projection should report a named pollutant, guideline/interim target, averaging period, coverage, and result. A five-minute PM state is not a WHO 24-hour comparison. |
| [OpenAQ AQI Hub](https://openaq.org/about/initiatives/aqi-hub/) | AQIs differ significantly between countries and can classify the same pollution differently. | Any numeric index must carry its scheme and revision; a bare `AQI` value is ambiguous. |
| [US EPA AirNow AQI technical document](https://document.airnow.gov/technical-assistance-document-for-the-reporting-of-daily-air-quailty.pdf) | The US AQI is an outdoor regulatory communication method for ozone, particulate matter, CO, NO2, and SO2. Daily PM uses 24-hour data; current PM reporting uses the separately defined NowCast. The reported AQI is the highest pollutant sub-index. | US AQI categories or colors must not be reused for the station's short-window indoor CO2/VOC/comfort combination. An exact US AQI would be a separate outdoor-oriented projection with its own data requirements. |
| [US EPA indoor-air overview](https://www.epa.gov/indoor-air-quality-iaq) | EPA indoor guidance emphasizes pollutant sources, ventilation, filtration, building context, and individual pollutants rather than publishing one general composite indoor score. | The station should keep actionable domains and provenance visible instead of hiding them behind one unexplained number. |
| [IQAir](https://www.iqair.com/) | Consumer presentation commonly pairs a named outdoor AQI with the dominant pollutant and live concentrations. | The useful pattern is explicit scheme plus dominant factor and raw context, not borrowing the label while changing the method. |
| [Indoor Air Quality, NCBI Bookshelf](https://www.ncbi.nlm.nih.gov/books/NBK234057/) | This 1981 reference is valuable historical background on pollutant-specific indoor concerns but predates current sensors, contemporary guidelines, and modern AQI communication. | It is supporting context, not a source for current product thresholds. |
| [Wikipedia indoor-air overview](https://en.wikipedia.org/wiki/Indoor_air_quality) | The overview illustrates the breadth of indoor pollutants, sources, building effects, and regional guidance. | It is useful for discovery only; normative decisions should cite primary standards, guidance, or sensor evidence. |
| [Health Canada residential formaldehyde guideline](https://www.canada.ca/en/health-canada/services/publications/healthy-living/residential-indoor-air-quality-guideline-formaldehyde.html) | The residential limits are 40 ppb over eight hours and 100 ppb over one hour, with source reduction and ventilation as control measures. | These values anchor the Enenra product bands but their distinct averaging periods are not copied or presented as compliance. |
| [WHO indoor-air formaldehyde guideline](https://www.afro.who.int/sites/default/files/2017-06/e94535.pdf) | WHO gives 0.1 mg/m3 over 30 minutes for formaldehyde. | A 30-minute HCHO product window is evidence-aligned, but Enenra's four ordinal bands remain its own semantics. |
| [German Environment Agency formaldehyde summary](https://www.umweltbundesamt.de/en/formaldehyde) | UBA summarizes the 0.1 mg/m3 indoor value as approximately 0.08 ppm and recommends source control and ventilation. | It corroborates the magnitude and action without creating a new named index or certified safety determination. |

## Recommended coordinate system

The current evaluator should be described as an **indoor-environment attention model**, with `Room
condition` as the human-facing name for `overall_attention`:

- particulate condition describes measured PM evidence and its time-window quality;
- measured CO2 is a ventilation/occupancy proxy, not a pollutant-only health index;
- formaldehyde is an independent 30-minute product domain with explicit producer-quality caveats, not a
  generic VOC proxy or a WHO/Health Canada compliance result;
- the present SGP30 TVOC output is an engineering signal for a mixed gas response, not compound-specific
  toxicology;
- temperature and relative humidity are comfort/building-condition factors, not air-pollution sub-indices;
- device health and data quality remain orthogonal to environmental condition;
- `dominant_factor` and `primary_action` explain why attention is requested.

The existing `good`, `fair`, `poor`, and `very_poor` values are ordinal product states. Their names alone
must not be treated as evidence that the station follows the US AQI, GO IAQS, WHO AQG, or another health
category system.

For future product work it may be useful to expose both a narrow **pollution/ventilation view** and the
broader **Room condition**. That split is not required by the current implementation and should not be
introduced until its user value, available sensor coverage, and display hierarchy are accepted.

## Time basis is part of the meaning

A current alert, a rolling exposure estimate, and a daily guideline/report are different products even
when they use the same pollutant and breakpoint number. Every assessment or external reference metric
must keep its time basis explicit.

The current five-minute PM window is deliberately an early-attention mechanism. It must not be described
as a WHO 24-hour guideline comparison, a daily US AQI, or a GO IAQS time-averaged report. A later design
may add a separate bounded longer-window exposure projection, but should not silently change the meaning
of the existing immediate Room condition.

The formaldehyde domain uses a fixed 30-minute mean from 30 one-minute monotonic buckets and product bands
at 40/80/100 ppb. Health Canada and WHO supply evidence anchors with different averaging periods; the combined
Enenra banding is intentionally not labelled as either publisher's result. SFA40 readings above its guaranteed
0–200 ppb accuracy interval remain classifiable with degraded quality rather than being discarded or presented
as equally accurate.

## Auxiliary external references

GO IAQS and WHO AQG are **auxiliary compatibility/reference targets**, not the station's governing model:

- neither shall determine which hardware must be fitted, how canonical sources are selected, or how the
  station-owned Room condition is calculated;
- the absence of either result shall not degrade otherwise valid measurements or Room condition;
- approximate threshold similarity is not conformance;
- if required inputs, window coverage, or other method conditions are absent, the named result is
  unavailable or omitted, not partially calculated under that name;
- licensing, attribution, name/logo use, and revision-change policy require review before publication.

A future output may be labelled `GO IAQS` only after selecting the exact published revision and
tier/score, implementing its pollutant coverage, units, time bases, breakpoints, aggregation, and quality
rules, and verifying the result. The present hardware may make some Starter inputs available, but that is
not an implementation decision or conformance claim.

A future output may be labelled as a `WHO AQG` comparison only for the exact pollutant, guideline or
interim target, averaging period, and document revision with sufficient time-window coverage. WHO does
not supply a composite score to substitute for Room condition; separate pollutant comparisons are the
honest representation.

Whether the eventual product exposes GO limits, the real-time GO IAQS Score, WHO pollutant comparisons,
some combination, or none remains open under `Q-REF-001`.

## Questions to resolve before an external projection is implemented

1. Which exact publisher, scheme/document revision, tier, guideline/interim target, and result type are
   in scope?
2. Which pollutants are mandatory, and is a subset explicitly permitted by that method?
3. What preprocessing, averaging windows, completeness rules, and update cadence are required?
4. How are multiple pollutant sub-results combined, if the method combines them at all?
5. What happens when one input is degraded, outside its guaranteed-accuracy range, or absent?
6. Which labels, colors, actions, and sensitive-group statements are method semantics rather than product
   artwork?
7. What reference vectors or independent implementation can verify exact calculations?
8. What attribution, trademark, copyright, or redistribution conditions apply?
9. Does the additional evaluator and bounded window state fit the accepted MCU resource budget?

Until these questions are answered, the station should expose its explanatory Room condition and raw
domain evidence without a numeric indoor AQI or named guideline result.
