import type { ComponentChildren } from 'preact';
import { Icon } from './Icon';

interface DisclosureProps {
  id?: string;
  title: string;
  hint?: string;
  value?: ComponentChildren;
  children: ComponentChildren;
  open?: boolean;
  onChange?: (open: boolean) => void;
}

export function SettingsRow({ title, children, ...props }: DisclosureProps) {
  return <Disclosure title={title} {...props}>
    <h3 class="settings-heading">{title}</h3>
    {children}
  </Disclosure>;
}

// Keep forms mounted when folded so their drafts and operation observers survive.
export function Disclosure({ id, title, hint, value, children, open, onChange }: DisclosureProps) {
  return <details class="disclosure" open={open}
    onToggle={onChange && ((event) => onChange(event.currentTarget.open))}>
    <summary id={id}>
      <span class="row-title"><strong>{title}</strong>{hint && <small>{hint}</small>}</span>
      <span class="row-value">{value}</span>
      <Icon name="navigation.next" />
    </summary>
    <div class="row-content">{children}</div>
  </details>;
}
