import type { JSX } from 'preact';
import { useEffect, useMemo, useRef, useState } from 'preact/hooks';

import { ConfigurationMutationError, mutateConfiguration } from './api';
import { createClientRequestId } from './clientRequestId';
import {
  configurationOperationFailureText, configurationSubmissionFailureText,
  observeConfigurationOperation, submissionResponseTimeoutMs,
} from './configurationTransaction';
import { attentionActionLabel, attentionFactorLabel } from './presentation';
import { PasswordInput } from './PasswordInput';
import type {
  AttentionAction, AttentionFactor, ConfigurationResponse, EvaluatorAttentionProfile,
  SystemHealthResponse,
} from './types';

interface EvaluatorProfileSettingsFormProps {
  configuration: ConfigurationResponse;
  authority?: SystemHealthResponse['subsystems']['authentication']['authority'];
  onConfigurationChanged: () => void;
}

const factors: readonly AttentionFactor[] = [
  'pm2_5', 'pm10', 'carbon_dioxide', 'nox_index', 'voc_index', 'tvoc', 'humidity_high', 'humidity_low',
  'temperature_high', 'temperature_low',
];

const factoryActions: Record<AttentionFactor, Exclude<AttentionAction, 'none'>> = {
  pm2_5: 'reduce_particle_sources',
  pm10: 'reduce_particle_sources',
  carbon_dioxide: 'improve_ventilation_if_outdoor_air_allows',
  nox_index: 'reduce_combustion_sources_and_ventilate_if_outdoor_air_allows',
  voc_index: 'reduce_voc_sources_and_ventilate_if_outdoor_air_allows',
  tvoc: 'reduce_voc_sources_and_ventilate_if_outdoor_air_allows',
  humidity_high: 'reduce_humidity',
  humidity_low: 'increase_humidity_cautiously',
  temperature_high: 'cool_room',
  temperature_low: 'warm_room',
};

const factorIndex = (factor: AttentionFactor) => factors.indexOf(factor);

const cloneProfile = (profile: EvaluatorAttentionProfile): EvaluatorAttentionProfile => ({
  ...profile,
  carbon_dioxide: [...profile.carbon_dioxide],
  tvoc: [...profile.tvoc],
  voc_index: [...profile.voc_index],
  nox_index: [...profile.nox_index],
  pm2_5: [...profile.pm2_5],
  pm10: [...profile.pm10],
  temperature: [...profile.temperature],
  relative_humidity: [...profile.relative_humidity],
  recovery_margin: [...profile.recovery_margin],
  factor_order: [...profile.factor_order],
  factor_actions: [...profile.factor_actions],
});

const isProfile = (value: unknown): value is EvaluatorAttentionProfile => {
  if (value === null || typeof value !== 'object') return false;
  const candidate = value as Partial<EvaluatorAttentionProfile>;
  return Array.isArray(candidate.carbon_dioxide) && candidate.carbon_dioxide.length === 3 &&
    Array.isArray(candidate.tvoc) && candidate.tvoc.length === 3 &&
    Array.isArray(candidate.voc_index) && candidate.voc_index.length === 3 &&
    Array.isArray(candidate.nox_index) && candidate.nox_index.length === 3 &&
    Array.isArray(candidate.pm2_5) && candidate.pm2_5.length === 3 &&
    Array.isArray(candidate.pm10) && candidate.pm10.length === 3 &&
    Array.isArray(candidate.temperature) && candidate.temperature.length === 6 &&
    Array.isArray(candidate.relative_humidity) && candidate.relative_humidity.length === 6 &&
    Array.isArray(candidate.recovery_margin) && candidate.recovery_margin.length === 8 &&
    Array.isArray(candidate.factor_order) && candidate.factor_order.length === 10 &&
    Array.isArray(candidate.factor_actions) && candidate.factor_actions.length === 10;
};

const strictlyIncreasing = (values: readonly number[]) =>
  values.every((value, index) => Number.isFinite(value) &&
    (index === 0 || values[index - 1] < value));

const minimumGap = (values: readonly number[], includeZero: boolean) => {
  const gaps = values.slice(1).map((value, index) => value - values[index]);
  if (includeZero) gaps.push(values[0]);
  return Math.min(...gaps);
};

const validProfile = (profile: EvaluatorAttentionProfile) => {
  const increasingFamilies = [profile.carbon_dioxide, profile.tvoc, profile.pm2_5, profile.pm10,
    profile.temperature, profile.relative_humidity, profile.voc_index, profile.nox_index];
  if (!increasingFamilies.every(strictlyIncreasing)) return false;
  if ([...profile.carbon_dioxide, ...profile.pm2_5, ...profile.pm10].some((value) => value < 0)) {
    return false;
  }
  if (profile.tvoc.some((value) => !Number.isInteger(value) || value < 0 || value > 0xffff_ffff)) {
    return false;
  }
  if (profile.relative_humidity[0] < 0 || profile.relative_humidity[5] > 100) return false;
  if ([...profile.voc_index, ...profile.nox_index].some((value) =>
    !Number.isInteger(value) || value < 1 || value >= 500)) return false;
  if (![60, 180, 300].includes(profile.particulate_window_seconds)) return false;
  if (![profile.worsening_dwell_seconds, profile.recovery_dwell_seconds]
    .every((value) => Number.isInteger(value) && value >= 0 && value <= 3600)) return false;
  const maximumMargins = [
    minimumGap(profile.carbon_dioxide, true), minimumGap(profile.pm2_5, true),
    minimumGap(profile.pm10, true), minimumGap(profile.tvoc, true),
    minimumGap(profile.temperature, false), minimumGap(profile.relative_humidity, false),
    minimumGap(profile.voc_index, true), minimumGap(profile.nox_index, true),
  ];
  if (!profile.recovery_margin.every((margin, index) =>
    Number.isFinite(margin) && margin >= 0 && margin < maximumMargins[index])) return false;
  if (profile.recovery_margin[6] > profile.voc_index[0] - 1 ||
    profile.recovery_margin[7] > profile.nox_index[0] - 1) return false;
  if (new Set(profile.factor_order).size !== factors.length ||
    !factors.every((factor) => profile.factor_order.includes(factor))) return false;
  return factors.every((factor, index) => profile.factor_actions[index] === 'none' ||
    profile.factor_actions[index] === factoryActions[factor]);
};

interface NumberFieldsProps {
  title: string;
  labels: readonly string[];
  values: readonly number[];
  step: string;
  disabled: boolean;
  onValue: (index: number, value: number) => void;
}

function NumberFields({ title, labels, values, step, disabled, onValue }: NumberFieldsProps) {
  return <fieldset class="evaluator-band">
    <legend>{title}</legend>
    <div class="evaluator-number-grid">
      {values.map((value, index) => <label key={labels[index]}>{labels[index]}
        <input type="number" step={step} value={String(value)} disabled={disabled}
          onInput={(event) => onValue(index, Number(event.currentTarget.value))} />
      </label>)}
    </div>
  </fieldset>;
}

export function EvaluatorProfileSettingsForm({
  configuration, authority, onConfigurationChanged,
}: EvaluatorProfileSettingsFormProps) {
  const setting = configuration.settings.find((candidate) =>
    candidate.key === 'evaluator.attention_profile');
  const active = isProfile(setting?.active) ? setting.active : undefined;
  const factory = isProfile(setting?.default) ? setting.default : undefined;
  const [draft, setDraft] = useState<EvaluatorAttentionProfile>();
  const [ownerPassword, setOwnerPassword] = useState('');
  const [busy, setBusy] = useState(false);
  const [message, setMessage] = useState<string>();
  const [failure, setFailure] = useState<string>();
  const acknowledgedRevision = useRef<number>();

  useEffect(() => {
    const preserveAcknowledgement = acknowledgedRevision.current === configuration.revision;
    acknowledgedRevision.current = undefined;
    setDraft(active === undefined ? undefined : cloneProfile(active));
    setOwnerPassword('');
    if (!preserveAcknowledgement) {
      setMessage(undefined);
      setFailure(undefined);
    }
  }, [configuration.revision]);

  const dirty = useMemo(() => active !== undefined && draft !== undefined &&
    JSON.stringify(active) !== JSON.stringify(draft), [active, draft]);
  const valid = draft !== undefined && validProfile(draft);
  const disabled = busy || authority === 'failed_closed' || authority === 'starting';

  if (setting === undefined || active === undefined || factory === undefined || draft === undefined) {
    return <section class="evaluator-settings" aria-labelledby="evaluator-settings-title">
      <div>
        <p class="eyebrow">Expert</p>
        <h3 id="evaluator-settings-title">Room-condition profile</h3>
      </div>
      <div class="settings-error">The evaluator profile is unavailable or malformed.</div>
    </section>;
  }

  const clearResult = () => {
    setMessage(undefined);
    setFailure(undefined);
  };

  const setThree = (
    key: 'carbon_dioxide' | 'tvoc' | 'voc_index' | 'nox_index' | 'pm2_5' | 'pm10', index: number, value: number,
  ) => {
    setDraft((current) => current === undefined ? current : {
      ...current, [key]: current[key].map((entry, entryIndex) =>
        entryIndex === index ? value : entry) as [number, number, number],
    });
    clearResult();
  };

  const setRange = (
    key: 'temperature' | 'relative_humidity' | 'recovery_margin', index: number, value: number,
  ) => {
    setDraft((current) => {
      if (current === undefined) return current;
      const updated = cloneProfile(current);
      updated[key][index] = value;
      return updated;
    });
    clearResult();
  };

  const moveFactor = (index: number, offset: -1 | 1) => {
    const destination = index + offset;
    if (destination < 0 || destination >= factors.length) return;
    setDraft((current) => {
      if (current === undefined) return current;
      const order = [...current.factor_order] as EvaluatorAttentionProfile['factor_order'];
      [order[index], order[destination]] = [order[destination], order[index]];
      return { ...current, factor_order: order };
    });
    clearResult();
  };

  const toggleFactor = (factor: AttentionFactor, enabled: boolean) => {
    const index = factorIndex(factor);
    setDraft((current) => {
      if (current === undefined) return current;
      const actions = [...current.factor_actions] as EvaluatorAttentionProfile['factor_actions'];
      actions[index] = enabled ? factoryActions[factor] : 'none';
      return { ...current, factor_actions: actions };
    });
    clearResult();
  };

  const submit = async (event: JSX.TargetedSubmitEvent<HTMLFormElement>) => {
    event.preventDefault();
    if (!dirty || !valid || disabled) return;
    const clientRequestId = createClientRequestId();
    setBusy(true);
    setMessage('Submitting one complete evaluator profile…');
    setFailure(undefined);
    let requestId: number | undefined;
    const controller = new AbortController();
    const timeout = window.setTimeout(() => controller.abort(), submissionResponseTimeoutMs);
    try {
      const accepted = await mutateConfiguration({
        expected_revision: configuration.revision,
        client_request_id: clientRequestId,
        ...(authority === 'configured' ? { owner_password: ownerPassword } : {}),
        updates: { 'evaluator.attention_profile': draft },
      }, controller.signal);
      if (accepted.client_request_id !== clientRequestId) {
        throw new Error('The device returned a mismatched configuration receipt.');
      }
      requestId = accepted.request_id;
      setMessage('Accepted. Validating, applying, and saving the profile…');
    } catch (reason) {
      if (reason instanceof ConfigurationMutationError) {
        setOwnerPassword('');
        setMessage(undefined);
        setFailure(configurationSubmissionFailureText(reason));
        setBusy(false);
        window.clearTimeout(timeout);
        return;
      }
      setMessage(configurationSubmissionFailureText(reason));
    } finally {
      window.clearTimeout(timeout);
    }

    const operation = await observeConfigurationOperation(clientRequestId, requestId);
    setOwnerPassword('');
    setBusy(false);
    if (operation === undefined) {
      setMessage(undefined);
      setFailure('The device did not publish a result in time. Refresh to verify the active profile.');
      return;
    }
    if (operation.state === 'succeeded') {
      setFailure(undefined);
      setMessage('Evaluator profile applied. Its windows and pending transitions restarted.');
      acknowledgedRevision.current = operation.resulting_revision;
      onConfigurationChanged();
      return;
    }
    setMessage(undefined);
    setFailure(configurationOperationFailureText(operation));
    if (operation.status === 'revision_conflict') onConfigurationChanged();
  };

  const threeLabels = ['Good upper', 'Fair upper', 'Poor upper'];
  const directionalLabels = [
    'Very poor low', 'Poor low', 'Fair low', 'Good high', 'Fair high', 'Poor high',
  ];
  const marginLabels = [
    attentionFactorLabel('carbon_dioxide'), attentionFactorLabel('pm2_5'),
    attentionFactorLabel('pm10'), attentionFactorLabel('tvoc'), 'Temperature', 'Humidity',
    `${attentionFactorLabel('voc_index')} · points`, `${attentionFactorLabel('nox_index')} · points`,
  ];

  return <section class="evaluator-settings" aria-labelledby="evaluator-settings-title">
    <div class="evaluator-settings-heading">
      <div>
        <p class="eyebrow">Expert</p>
        <h3 id="evaluator-settings-title">Room-condition profile</h3>
        <p>One atomic profile controls assessment only. Raw measurements and source selection are unchanged.</p>
      </div>
      <button type="button" class="secondary" disabled={disabled || !dirty &&
        JSON.stringify(active) === JSON.stringify(factory)}
        onClick={() => {
          setDraft(cloneProfile(factory));
          setMessage('Factory values selected. Apply to commit the restore.');
          setFailure(undefined);
        }}>Restore factory values</button>
    </div>

    <form onSubmit={(event) => void submit(event)}>
      <p>VOC Index takes precedence over tVOC when current. NOx is assessed separately when supported.
        Index bands are event-control thresholds, not exposure or health limits; use values from 1 to 499.</p>
      <div class="evaluator-bands">
        <NumberFields title={`${attentionFactorLabel('carbon_dioxide')} · ppm`}
          labels={threeLabels} values={draft.carbon_dioxide}
          step="1" disabled={disabled} onValue={(index, value) =>
            setThree('carbon_dioxide', index, value)} />
        <NumberFields title={`${attentionFactorLabel('tvoc')} signal · ppb`}
          labels={threeLabels} values={draft.tvoc} step="1" disabled={disabled}
          onValue={(index, value) => setThree('tvoc', index, value)} />
        <NumberFields title={`${attentionFactorLabel('voc_index')} · points`}
          labels={threeLabels} values={draft.voc_index} step="1" disabled={disabled}
          onValue={(index, value) => setThree('voc_index', index, value)} />
        <NumberFields title={`${attentionFactorLabel('nox_index')} · points`}
          labels={threeLabels} values={draft.nox_index} step="1" disabled={disabled}
          onValue={(index, value) => setThree('nox_index', index, value)} />
        <NumberFields title={`${attentionFactorLabel('pm2_5')} · µg/m³`}
          labels={threeLabels} values={draft.pm2_5} step="0.1" disabled={disabled}
          onValue={(index, value) => setThree('pm2_5', index, value)} />
        <NumberFields title={`${attentionFactorLabel('pm10')} · µg/m³`}
          labels={threeLabels} values={draft.pm10}
          step="0.1" disabled={disabled} onValue={(index, value) => setThree('pm10', index, value)} />
        <NumberFields title="Temperature · °C" labels={directionalLabels} values={draft.temperature}
          step="0.1" disabled={disabled} onValue={(index, value) =>
            setRange('temperature', index, value)} />
        <NumberFields title="Relative humidity · %" labels={directionalLabels}
          values={draft.relative_humidity} step="0.1" disabled={disabled}
          onValue={(index, value) => setRange('relative_humidity', index, value)} />
      </div>

      <fieldset class="evaluator-timing">
        <legend>Windows and transitions</legend>
        <label>PM averaging window
          <select value={String(draft.particulate_window_seconds)} disabled={disabled}
            onChange={(event) => {
              setDraft({ ...draft, particulate_window_seconds:
                Number(event.currentTarget.value) as 60 | 180 | 300 });
              clearResult();
            }}>
            <option value="60">60 seconds</option>
            <option value="180">180 seconds</option>
            <option value="300">300 seconds</option>
          </select>
        </label>
        <label>Worsening dwell · seconds
          <input type="number" min="0" max="3600" step="1"
            value={String(draft.worsening_dwell_seconds)} disabled={disabled}
            onInput={(event) => {
              setDraft({ ...draft, worsening_dwell_seconds: Number(event.currentTarget.value) });
              clearResult();
            }} />
        </label>
        <label>Recovery dwell · seconds
          <input type="number" min="0" max="3600" step="1"
            value={String(draft.recovery_dwell_seconds)} disabled={disabled}
            onInput={(event) => {
              setDraft({ ...draft, recovery_dwell_seconds: Number(event.currentTarget.value) });
              clearResult();
            }} />
        </label>
      </fieldset>

      <NumberFields title="Recovery margins" labels={marginLabels} values={draft.recovery_margin}
        step="0.1" disabled={disabled} onValue={(index, value) =>
          setRange('recovery_margin', index, value)} />

      <fieldset class="evaluator-priority">
        <legend>Equal-level factor priority</legend>
        <p>Top wins when multiple factors have the same Room-condition level.</p>
        <ol>
          {draft.factor_order.map((factor, index) => <li key={factor}>
            <span>{attentionFactorLabel(factor)}</span>
            <span class="factor-buttons">
              <button type="button" onClick={() => moveFactor(index, -1)}
                disabled={disabled || index === 0}
                aria-label={`Move ${attentionFactorLabel(factor)} up`}>↑</button>
              <button type="button" onClick={() => moveFactor(index, 1)}
                disabled={disabled || index + 1 === factors.length}
                aria-label={`Move ${attentionFactorLabel(factor)} down`}>↓</button>
            </span>
          </li>)}
        </ol>
      </fieldset>

      <fieldset class="evaluator-actions">
        <legend>Include in room-condition assessment</legend>
        <p>Unchecked factors do not affect condition levels or recommendations. Their readings, history,
          compensation, and hardware diagnostics remain active. High and low limits are independent.</p>
        {factors.map((factor, index) => <label class="checkbox-field" key={factor}>
          <input type="checkbox" checked={draft.factor_actions[index] !== 'none'}
            disabled={disabled} onChange={(event) => toggleFactor(factor, event.currentTarget.checked)} />
          <span><strong>{attentionFactorLabel(factor)}</strong><small>
            {attentionActionLabel(factoryActions[factor])}</small></span>
        </label>)}
      </fieldset>

      {!valid && <div class="configuration-result error" role="alert">
        Keep every band strictly ordered and index thresholds within 1–499. Dwell must be within
        0–3600 seconds. Recovery margins must be below the smallest adjacent band width; for indices,
        Good upper minus its margin must remain at least 1.
      </div>}
      {authority === 'configured' && <label>Device password confirmation
        <PasswordInput value={ownerPassword} onValue={setOwnerPassword} maxLength={64}
          autoComplete="current-password" required={dirty} disabled={disabled} />
      </label>}
      <button type="submit" disabled={disabled || !dirty || !valid}>
        {busy ? 'Applying profile…' : 'Apply complete profile'}
      </button>
      {message && <div class="configuration-result progress" role="status">{message}</div>}
      {failure && <div class="configuration-result error" role="alert">{failure}</div>}
    </form>
  </section>;
}
