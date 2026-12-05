interface VisiblePollOptions {
  enabled?: () => boolean;
  abortWhenHidden?: boolean;
  onVisible?: () => void;
}

// The resource returns its next delay. An undefined delay stops a one-shot poll.
export function startVisiblePoll(
  read: (signal: AbortSignal) => Promise<number | undefined>,
  { enabled = () => true, abortWhenHidden = false, onVisible }: VisiblePollOptions = {},
) {
  let stopped = false;
  let finished = false;
  let timer = 0;
  let request: AbortController | undefined;
  let resume = false;
  const canPoll = () => !stopped && !finished && !document.hidden && enabled();

  const poll = async () => {
    if (!canPoll() || request) return;
    const active = new AbortController();
    request = active;
    const delay = await read(active.signal).finally(() => { request = undefined; });
    if (stopped) return;
    if (resume) {
      resume = false;
      if (canPoll()) void poll();
      return;
    }
    if (active.signal.aborted) return;
    if (delay === undefined) {
      finished = true;
      document.removeEventListener('visibilitychange', visibility);
    } else if (canPoll()) {
      timer = window.setTimeout(poll, delay);
    }
  };
  const refresh = () => {
    window.clearTimeout(timer);
    if (canPoll() && request?.signal.aborted) resume = true;
    else void poll();
  };
  const visibility = () => {
    if (document.hidden && abortWhenHidden) request?.abort();
    if (!document.hidden) onVisible?.();
    refresh();
  };
  document.addEventListener('visibilitychange', visibility);
  void poll();
  return {
    refresh,
    stop: () => {
      stopped = true;
      request?.abort();
      window.clearTimeout(timer);
      document.removeEventListener('visibilitychange', visibility);
    },
  };
}
