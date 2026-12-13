import type { ConfigurationMutationValue, ConfigurationSetting } from './types';

type Draft = Record<string, ConfigurationMutationValue>;
const modes: Record<string, string> = { fixed: 'Fixed', scheduled: 'Scheduled', automatic: 'Automatic' };
const levels: Record<string, string> = {
  night: 'Night', low: 'Low', medium: 'Medium', high: 'High',
};
export const isBrightness = (key: string) => key.startsWith('brightness.');

// A mode switch preserves unsaved drafts, but only visible fields are applied.
export const brightnessVisible = (key: string, mode: ConfigurationMutationValue) => {
  if (key === 'brightness.mode') return true;
  if (key === 'brightness.level') return mode === 'fixed';
  if (key.endsWith('_level')) return mode !== 'fixed';
  return mode === 'scheduled';
};

export function brightnessError(settings: ConfigurationSetting[], draft: Draft) {
  const mode = draft['brightness.mode'];
  if (!mode || mode === 'fixed') return;
  if (mode === 'scheduled') {
    const start = draft['brightness.night_start'];
    const end = draft['brightness.night_end'];
    if (!start || !end || start === end) return 'Choose different start and end times.';
  }
  const choices = settings.find(item => item.key === 'brightness.day_level')?.options;
  if (choices && choices.indexOf(String(draft['brightness.night_level'])) > choices.indexOf(String(draft['brightness.day_level']))) {
    return mode === 'automatic' ? 'Minimum exceeds maximum.' : 'Night level exceeds day level.';
  }
}

interface Props {
  settings: ConfigurationSetting[];
  draft: Draft;
  disabled: boolean;
  update: (key: string, value: string) => void;
  error?: string;
}

export function BrightnessFields({ settings, draft, disabled, update, error }: Props) {
  const mode = draft['brightness.mode'];
  const automatic = mode === 'automatic';
  const select = (key: string, label: string, options = levels) => {
    const descriptor = settings.find(item => item.key === key);
    if (!descriptor) return null;
    return <label class="grid min-w-0 gap-1.5 text-sm text-base-content/80" key={key}>
      {label}
      <select class="d-select w-full min-w-0" value={String(draft[key] ?? descriptor.active)}
        onChange={event => update(key, event.currentTarget.value)} disabled={disabled}>
        {descriptor.options.map(token => <option key={token} value={token}>{options[token]}</option>)}
      </select>
    </label>;
  };
  return <section class="d-card d-card-border grid min-w-0 gap-3 bg-base-300 p-4" aria-labelledby="brightness-title">
    <div>
      <h4 id="brightness-title">Brightness</h4>
      <small>One level controls the display and RGB indicator. The indicator stays visible at night.</small>
    </div>
    {select('brightness.mode', 'Mode', modes)}
    {mode === 'scheduled' && <>
      <small>Uses device local time. Day levels apply until the clock is set.
        {settings.find(item => item.key === 'brightness.mode')?.options.includes('automatic') &&
          ' Night and day levels also set the limits for automatic brightness.'}</small>
      <div class="grid min-w-0 grid-cols-[repeat(auto-fit,minmax(min(100%,8.5rem),1fr))] gap-3">
        {['start', 'end'].map((part, index) => {
          const key = 'brightness.night_' + part;
          return <label class="grid min-w-0 gap-1.5 text-sm text-base-content/80" key={key}>
            {index === 0 ? 'Night starts' : 'Night ends'}
            <input class="d-input w-full min-w-0" type="time" required value={String(draft[key] ?? '')}
              disabled={disabled} onInput={event => update(key, event.currentTarget.value)} />
          </label>;
        })}
      </div>
    </>}
    {automatic && <small>Ambient light adjusts brightness between the night and day levels.
      It starts halfway and holds the last level if readings stop.</small>}
    {mode === 'fixed' ? select('brightness.level', 'Level') :
      <div class="grid min-w-0 grid-cols-[repeat(auto-fit,minmax(min(100%,7rem),1fr))] gap-3">
        {select('brightness.night_level', automatic ? 'Minimum' : 'Night level')}
        {select('brightness.day_level', automatic ? 'Maximum' : 'Day level')}
      </div>}
    {error && <div class="d-alert d-alert-soft d-alert-error" role="alert">{error}</div>}
  </section>;
}
