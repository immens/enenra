import { byteLength } from './settingsValidation';
import { useEffect, useLayoutEffect, useState } from 'preact/hooks';
import type { SystemHealthResponse } from './types';

// A confirmation belongs to the current authority and visible set of fields.
export function useDevicePassword(
  authority?: SystemHealthResponse['subsystems']['authentication']['authority'], expert?: boolean,
) {
  const [password, setPassword] = useState('');
  useLayoutEffect(() => setPassword(''), [authority, expert]);
  return [authority === 'configured' ? password : '', setPassword] as const;
}

interface PasswordInputProps {
  name?: string;
  value?: string;
  minLength?: number;
  maxLength?: number;
  autoComplete: 'current-password' | 'new-password';
  required?: boolean;
  disabled?: boolean;
  onEdit?: () => void;
  onValue?: (value: string) => void;
}

export function PasswordInput({
  name, value, minLength, maxLength, autoComplete, required, disabled, onEdit, onValue,
}: PasswordInputProps) {
  const [visible, setVisible] = useState(false);

  useEffect(() => {
    if (disabled || value === '') setVisible(false);
  }, [disabled, value]);

  return <span class="grid grid-cols-[minmax(0,1fr)_auto] gap-2">
    <input class="d-input w-full" name={name} value={value}
      ref={(input) => {
        if (input && autoComplete === 'current-password' && maxLength) {
          input.setCustomValidity(byteLength(input.value) > maxLength ? `Use at most ${maxLength} UTF-8 bytes.` : '');
        }
      }}
      onInput={(event) => {
        if (autoComplete === 'current-password' && maxLength) {
          event.currentTarget.setCustomValidity(byteLength(event.currentTarget.value) > maxLength
            ? `Use at most ${maxLength} UTF-8 bytes.` : '');
        }
        onEdit?.();
        onValue?.(event.currentTarget.value);
      }}
      {...(visible ? { type: 'text' } : { type: 'password' })}
      minlength={minLength} maxlength={maxLength}
      autocomplete={autoComplete} required={required} disabled={disabled} />
    <button class="d-btn d-btn-soft" type="button" aria-pressed={visible}
      onClick={() => setVisible((current) => !current)} disabled={disabled}>
      {visible ? 'Hide' : 'Show'}
    </button>
  </span>;
}
