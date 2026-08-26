import { useEffect, useState } from 'preact/hooks';

interface PasswordInputProps {
  name?: string;
  value?: string;
  minLength?: number;
  maxLength: number;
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

  return <span class="password-input">
    <input name={name} value={value}
      onInput={(event) => {
        onEdit?.();
        onValue?.(event.currentTarget.value);
      }}
      type={visible ? 'text' : 'password'} minlength={minLength} maxlength={maxLength}
      autocomplete={autoComplete} required={required} disabled={disabled} />
    <button type="button" aria-pressed={visible}
      onClick={() => setVisible((current) => !current)} disabled={disabled}>
      {visible ? 'Hide' : 'Show'}
    </button>
  </span>;
}
