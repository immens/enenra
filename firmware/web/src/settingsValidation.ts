const encoder = new TextEncoder();
export const byteLength = (text: string) => encoder.encode(text).length;

const decimalIpv4 = (text: string) => /^(?:\d{1,3}\.){3}\d{1,3}$/.test(text) &&
  text.split('.').every((part) => Number(part) <= 255);

export function unicastIpv4(text: string) {
  const first = Number(text.split('.')[0]);
  return decimalIpv4(text) && first > 0 && first !== 127 && first < 224;
}

export function validHost(text: string, sntp = false) {
  if (!text || text.length > 253) return false;
  if (/^[\d.]+$/.test(text)) return sntp ? unicastIpv4(text) : decimalIpv4(text);
  const labels = text.split('.');
  if (labels.length <= 4 && labels.every((part) => /^(?:\d*|0x[\da-f]*)$/i.test(part))) return false;
  const name = sntp && text.endsWith('.') ? text.slice(0, -1) : text;
  return name.split('.').every((part) => /^[a-z0-9](?:[a-z0-9-]{0,61}[a-z0-9])?$/i.test(part));
}
