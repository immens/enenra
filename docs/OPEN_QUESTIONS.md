# Open product questions

Applicable unanswered questions for the connected standalone iteration. Accepted answers belong in
the [SRS](SRS.md), with rationale in [Decisions](DECISIONS.md). See the
[resolved-question index](archive/RESOLVED_QUESTIONS_2026-12-08.md) for historical answers and the
[roadmap](ROADMAP.md) for deferred scope.

## Приоритеты

- **P0** — без ответа нельзя зафиксировать PoC или начать затрагиваемую реализацию без существенного риска переделки.
- **P1** — нужен до реализации соответствующей подсистемы или до интеграционного тестирования.

## P1 — аппаратные параметры реализации

12. **Q-HW-002.** Core acquisition/aggregation/evaluation/persistence/`StationModel` correctness уже не может зависеть от PSRAM (`DEC-090`). Для выбранных Waveshare 29318 и LVGL 9 остаётся определить bounded размещение framebuffer, partial draw/DMA buffers, assets и renderer state между 8 MiB PSRAM и internal RAM.
13. **Q-HW-005.** Для единственной sensor I2C-шины приняты SDA=GPIO5 и SCL=GPIO6. SCD30 endpoint profile закрыт в `DEC-073`: 50 kHz, 200 ms clock-stretch wait и 250 ms transaction timeout только для `0x61`. Остаётся выбрать default endpoint timing и pull-up policy. Текущие модули питаются от 5 V через собственные стабилизаторы и могут иметь разные локальные подтяжки, поэтому точное эквивалентное сопротивление, ёмкость и длина временной breadboard-комбинации не должны становиться product constants; нужны пропорциональные критерии 3.3 V electrical compatibility и populated-bus acceptance.
14. **Q-HW-008.** Какую software bus-recovery sequence реализовать; аппаратный reset/power-cycle отдельных сенсоров текущим стендом не предусмотрен.
15. **Q-HW-015.** Какой current-limited load switch/eFuse, номинальный предел, downstream capacitance,
    output discharge и fault/PG indication использовать для default-off питания выбранного дисплейного модуля?
    Waveshare 29318 не выводит отдельное питание microSD, поэтому внешний carrier может изолировать только весь
    модуль. Выбор выполняется после измерения startup/steady/peak тока исправных LCD, максимальной подсветки, touch
    и карты; отказ карты не должен просаживать остальную станцию (`HW-029`, `TEST-029`).
16. **Q-HW-014.** Для RTC принят DS3231-family mini-module на local-system I2C1 SDA=GPIO15/SCL=GPIO7, питание 3.3 V, адрес `0x68`, endpoint 100 kHz и отсутствие обязательного interrupt/clock-output GPIO (`DEC-102`). Operational validity определяется coherent read, корректным календарём и `OSF=0`, не зависит от inventory и не хранит NVS-маркер; источники установки — NTP и явная manual synchronization, RTC хранит UTC. До приезда модуля остаются открытыми только фактическая маркировка IC, химия backup cell, наличие/совместимость зарядной цепи, реальные подтяжки и 3.3 V levels, retention/OSF behavior и populated-bus acceptance вместе с выбранным touch endpoint по `TEST-027`.

## P1 — локальный UI

The fixed-screen display is implemented. The remaining questions concern physical-panel acceptance
and unsettled display preferences.

17. **Q-UI-001.** Main и system/diagnostics, inventory-derived expected-domain layout, viewer/maintainer roles, five primary journeys, progressive disclosure и secret-free network-status content уже приняты (`DEC-092`, `DEC-099`, `DEC-122`). Физический дисплей использует фиксированные экраны (`DEC-202`). Согласованы список и детали Devices (`DEC-205`), тренды в ячейках Gases (`DEC-206`) и просмотр деталей измерений через Devices → Readings (`DEC-207`). Компоновка остальных экранов и читаемость подлежат проверке на панели.
19. **Q-UI-003.** Общая environmental/device/action semantics между human-facing outputs уже обязательна, и color-only encoding запрещён (`DEC-092`, `DEC-099`). Источники пиктограмм и общий каталог приняты в `UI-039`/`DEC-196`. Остаются final icon placement, physical readability, exact colors, categories, short texts, typography и другие display-specific visual tokens для каждого quality/attention state.
21. **Q-UI-006.** Brightness and night-mode settings are Web-owned; the physical display has no editable settings (`UI-024`, `UI-041`, `DEC-200`). Ambient auto-dim requires a selected light sensor, and scheduled transitions require valid wall time and local time-zone configuration. Defaults/ranges and optional screen-off remain open.

## P1 — конфигурация и хранение

27. **Q-CFG-002.** Каков оставшийся реестр реально включённых runtime settings с exact defaults, range,
mutability, sensitivity, restart requirement и ordinary/expert disclosure? Один presentation-independent
registry редактируется через LAN/captive Web; локальный дисплей читает применимые значения, а inventory остаётся отдельным persistent
system state. Один Personal network profile уже зафиксирован в `DEC-121` и реализован в `NET-CONFIG-01`; остаются Web, MQTT,
timezone/time и display. Профиль оценки описан в `DEC-156` с изменениями по `DEC-219`.
The RGB pixel count is settled as a build-time hardware choice of 1, 3 or 5 (`DEC-228`).
Build-time source preference, GPIO/bus mappings, compiled components, fixed capacities и protocol/hardware safety limits
настройками не являются. `indicator.brightness_level` уже принят как ordinary/non-secret/live enum
`off|dim|normal|bright` с bench default `bright` (`DEC-114`). Нужны ещё точные display-brightness/night
defaults. Manual wall-clock synchronization уже определена как отдельная non-persistent authorized operation
(`DEC-157`, `TIME-004`), а не setting. `system.time_zone` уже принят как ordinary/non-secret/live
IANA identifier до 64 UTF-8 bytes с default `Etc/UTC`; generated POSIX rule не хранится (`DEC-140`).
Common location уже зафиксирован как ordinary/non-secret/live `system.location.latitude`,
`system.location.longitude`. По умолчанию обе координаты не заданы (`DEC-222`).
Weather configuration now also includes provider selection and provider-scoped write-only API keys;
the refresh choices remain 15m/30m/1h/3h with default 1h (`DEC-195`, `WTHR-005`/`018`).
Geocoding suggestion не может применяться без явного подтверждения
(`DEC-137`, `DEC-140`).

## P1 — maintenance and local recovery controls

30. **Q-MAINT-001.** Какие конкретные настройки и операции каждого maintained sensor family разрешаются владельцу?
Для каждой manufacturer command нужен explicit allowlist и классификация read-only/volatile/persistent,
non-disruptive/disruptive/destructive, calibration/factory-oriented; допустимые lifecycle states; acquisition
exclusion; timeout/progress/result; authorization/confirmation; write-endurance и reset effects. Наличие команды в
datasheet или vendor library само по себе не делает её безопасной product feature. `DEC-152` уже ограничивает
persistence редкими explicit fixed integration/configuration values через project NVS и запрещает measurements,
filter state, learned baselines, algorithm state и maintenance progress; это не является разрешением конкретной
команды. `DEC-178`/`MAINT-012` explicitly accepts SCD30/SCD4x expert ASC/FRC and SCD4x full sensor reset,
with manufacturer-specific persistence/rollback warnings and fake-only implementation validation. SPS30
manual `fan_cleaning` полностью принят в `DEC-155` и `MAINT-011`; вопрос остаётся открытым только для остальных
команд SPS30 и остальных maintained sensor families.

## P0 — connected security и bootstrap

48. **Q-SEC-003.** Какой конкретный ESP32-S3 eFuse key block резервируем для device-unique `HMAC_UP` key
и как выглядит owner-run provisioning/acceptance procedure: проверка свободного блока, генерация и
необратимая запись, подтверждение purpose/read-protection без раскрытия key material, очистка plaintext
`enenra_data`, первый encrypted enrollment, reboot/readback и passive external-flash evidence? Runtime
adapter уже умеет только проверить и использовать заранее записанный key и fail-closed при несовпадении;
никакой build/boot/test/factory-reset flow не должен автоматически писать eFuse. Ответ блокирует
production provisioning, сохранение реальных credentials и release claim, но не compile-only проверку
защищённой ветки.

## P1 — внешние индексы и рекомендации

**Q-SGP4X-002 — resolved.** The owner accepted PM2.5, PM10, CO2, NOx Index, VOC Index, tVOC,
then the existing comfort order; combustion-source reduction with the outdoor-air caveat for NOx;
and index bands in the existing expert profile with common transition delays. See `DEC-173`.

51. **Q-REF-001.** Какие auxiliary external projections вообще реализуем и в каком точном виде? Для GO
IAQS нужно выбрать published revision, `Starter`/`Ultimate` limits, real-time Score или явно разрешённую
комбинацию, обязательное pollutant coverage, units, time bases, completeness/quality rules и verification
vectors. Для WHO AQG нужно выбрать document revision, конкретные pollutants, guideline/interim targets,
averaging periods и coverage rules; единого WHO AQI не существует. Для обоих до публикации отдельно
проверяются attribution, copyright/trademark/name-use и update policy. Текущее наличие PM2.5 и measured
CO2 не считается реализацией или соответствием. Вопрос не блокирует station-owned Room condition
(`DEC-112`, `REF-001` through `REF-005`).

## P1 — надёжность и приёмка

34. **Q-NFR-006.** Максимальное время блокировки I2C/UI/storage операций и watchdog deadlines?

35. **Q-NFR-011.** What observation window and workload are sufficient for sustained operation
on the actual assembly? Revisit the former 72-hour minimum using measured recovery cycles,
publication gaps and heap/stack trends. Identify which bench evidence still applies after
assembly changes. Record the rationale with `NFR-011` and `TEST-020` as evidence becomes available.
The resource criteria from `Q-NFR-005` were revised in `DEC-234`. Include peak allocation and
task-stack evidence for the selected workload under `NFR-009` and `NFR-016`.
