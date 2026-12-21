import { icons, type IconName } from 'enenra-icons';
import sprite from 'enenra-sprite.svg';

// All current uses accompany visible text, so the artwork is decorative for assistive technology.
export function Icon({ name, class: classes = 'size-5' }: { name: IconName; class?: string }) {
  const icon = icons[name];
  return <svg class={`inline-block shrink-0 align-middle ${classes}`} viewBox={icon.viewBox}
    aria-hidden="true" focusable="false">
    <use href={`${sprite}#${icon.symbol}`} />
  </svg>;
}
