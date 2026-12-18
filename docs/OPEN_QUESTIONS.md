# Open product questions

Owner decisions for the connected standalone iteration. Block only work that depends on an
unanswered choice. The [queue](../PLAN.md#current-work-queue) tracks investigations and physical
checks, including those still carrying historical question IDs. See the [SRS](SRS.md) for accepted
behavior, [Decisions](DECISIONS.md) for rationale, the [historical index](archive/RESOLVED_QUESTIONS_2026-12-08.md)
for earlier answers and the [roadmap](ROADMAP.md) for deferred choices.

P0 blocks the affected release or irreversible step. P1 needs a choice before committing to the
affected behavior or hardware.

## P1 — аппаратные параметры реализации

15. **Q-HW-015.** Какой current-limited load switch/eFuse, номинальный предел, downstream capacitance,
    output discharge и fault/PG indication использовать для default-off питания выбранного дисплейного модуля?
    Waveshare 29318 не выводит отдельное питание microSD, поэтому внешний carrier может изолировать только весь
    модуль. Выбор выполняется после измерения startup/steady/peak тока исправных LCD, максимальной подсветки, touch
    и карты; отказ карты не должен просаживать остальную станцию (`HW-029`, `TEST-029`).

## P1 — локальный UI

- **Q-UI-001.** Which remaining panel layouts should ship?
- **INVENTORY-UI.** Should the panel offer rescan and approval of a changed sensor set,
  or should those actions stay in Web?
  Reconcile `UI-021` and `UI-041` with [current ownership](ARCHITECTURE.md#current-endpoint-and-deferred-boundaries)
  before changing access.
- **Q-UI-003.** Which remaining icons, status colors, category labels and text sizes work for the
  owner on the panel? Preserve the [reading distances](DECISIONS.md#reading-distances-dec-239),
  [assessment colors](DECISIONS.md#assessment-colors-dec-240) and [Status decisions](DECISIONS.md#panel-status-line-dec-241).
  See [physical trials](../PLAN.md#final-display-ui-01).

## P1 — конфигурация и хранение

- **Q-CFG-002.** Which remaining settings, defaults or expert controls need a product change
  after the [settings comparison](../PLAN.md#current-work-queue)? Keep settled behavior in
  the [configuration requirements](SRS.md#91-configuration), including the approved brightness
  modes and user-adjustable evaluation profile.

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

Для SPS30 согласовано влияние флагов на качество PM ([DEC-243](DECISIONS.md#measurement-and-service-contracts-dec-243)).
Остаётся определить, как подтвердить восстановление вентилятора после FAN. Этот бит сам
не сбрасывается. Разрешения на автоматическую очистку регистра пока нет.

## P0 — connected security и bootstrap

48. **Q-SEC-003.** Какой конкретный ESP32-S3 eFuse key block резервируем для device-unique `HMAC_UP` key
и как выглядит owner-run provisioning/acceptance procedure: проверка свободного блока, генерация и
необратимая запись, подтверждение purpose/read-protection без раскрытия key material, очистка plaintext
`enenra_data`, первый encrypted enrollment, reboot/readback и passive external-flash evidence? Runtime
adapter уже умеет только проверить и использовать заранее записанный key и fail-closed при несовпадении;
никакой build/boot/test/factory-reset flow не должен автоматически писать eFuse. Ответ блокирует
production provisioning, сохранение реальных credentials и release claim, но не compile-only проверку
защищённой ветки.

## P1 — надёжность и приёмка

**Q-NFR-011.** What observation window and workload suffice for sustained operation on the
actual assembly? Agree the release criterion using measured recovery cycles, publication gaps,
heap and stack trends. Identify which earlier evidence still applies after assembly changes
(`NFR-011`, `TEST-020`).
