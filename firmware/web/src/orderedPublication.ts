export function createOrderedPublication<Snapshot>(publish: (snapshot: Snapshot) => void) {
  let started = 0;
  let published = 0;
  return () => {
    const read = ++started;
    return (snapshot: Snapshot): boolean => {
      if (read < published) return false;
      published = read;
      publish(snapshot);
      return true;
    };
  };
}
