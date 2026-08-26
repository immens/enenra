export const createClientRequestId = () => {
  const words = new Uint32Array(2);
  crypto.getRandomValues(words);
  const value = (words[0] & 0x001f_ffff) * 0x1_0000_0000 + words[1];
  return value === 0 ? 1 : value;
};
