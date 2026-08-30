# Absolute-humidity evaluator

This stateless `IEvaluator` computes `absolute_humidity` from the current canonical temperature
and relative humidity using the Magnus formula. It preserves input quality and provenance.
The fixed-capacity pipeline orders the dependencies.

The stable ID `absolute_humidity_magnus_v1` identifies the algorithm. Only SGP30 uses the
result, so the build registers and compiles this evaluator only with SGP30 enabled. A second
consumer may need a wider build condition without changing the evaluator interface.

The coefficients and absolute-humidity conversion match the formula published for SGP30 humidity compensation, but no
Sensirion driver type, lifecycle, command, or wire representation enters this component. SGP30 independently converts
the resulting grams-per-cubic-metre metric into its unsigned 8.8 device word.

Host tests cover required inputs, units, formula output, source quality, timestamps, and bounded provenance under
`firmware/tests/host/core/pipeline/absolute_humidity_test.cpp`.
