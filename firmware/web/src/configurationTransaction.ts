import { useEffect, useRef, useState } from 'preact/hooks';

import {
  MutationHttpError, fetchConfigurationMutationOperation, mutateConfiguration,
} from './api';
import { identifierLabel } from './presentation';
import { createClientRequestId } from './clientRequestId';
import { observeOperation } from './observeOperation';
import { configurationFeedbackForRevision, receiveOperationReceipt, type ConfigurationFeedback } from './operationReceipt';
import type { ConfigurationMutationOperationResponse, ConfigurationMutationRequest } from './types';

const configurationSubmissionFailureText = (reason: unknown) => {
  if (!(reason instanceof MutationHttpError)) {
    return 'The submission response was interrupted. Checking whether the device accepted it…';
  }
  switch (reason.statusCode) {
    case 400:
      return 'One or more settings were rejected. Refresh and review this section.';
    case 401:
      return 'The device password is incorrect.';
    case 409:
      return 'Another settings change is already in progress.';
    case 429:
      return `Too many attempts. Try again in ${reason.retryAfterSeconds ?? 1} seconds.`;
    case 503:
      return 'Configuration is temporarily unavailable. Review diagnostics.';
    default:
      return `The settings request failed (HTTP ${reason.statusCode}).`;
  }
};

const configurationOperationFailureText = (
  operation: ConfigurationMutationOperationResponse,
) => {
  switch (operation.status) {
    case 'revision_conflict':
      return 'Settings changed before this update could be saved. Check the current values and try again.';
    case 'invalid_update':
      return 'The device rejected one or more setting values.';
    case 'apply_failed':
      return 'The device could not apply this settings generation. The previous generation remains active.';
    case 'persistence_failed_rolled_back':
      return 'The device could not save this change and restored the previous settings.';
    case 'persistence_outcome_unknown':
      return 'The device could not confirm what was saved. Restart the station and review the active settings.';
    case 'rollback_failed':
      return 'The device could not restore the previous settings. Review diagnostics.';
    case 'none':
    case 'applied':
      return `The settings change failed (${identifierLabel(operation.status)}).`;
  }
};

async function submitConfiguration(
  signal: AbortSignal,
  payload: Omit<ConfigurationMutationRequest, 'client_request_id'>,
  setMessage: (message: string) => void,
): Promise<{ operation?: ConfigurationMutationOperationResponse; failure?: string } | undefined> {
  const clientRequestId = createClientRequestId();
  const submission = new AbortController();
  const abortSubmission = () => submission.abort();
  signal.addEventListener('abort', abortSubmission, { once: true });
  let requestId: number | undefined;
  try {
    requestId = await receiveOperationReceipt(clientRequestId, (requestSignal) =>
      mutateConfiguration({ ...payload, client_request_id: clientRequestId }, requestSignal), submission);
    if (signal.aborted) return;
    setMessage('Accepted. Applying and saving settings…');
  } catch (reason) {
    if (signal.aborted) return;
    const message = configurationSubmissionFailureText(reason);
    if (reason instanceof MutationHttpError) return { failure: message };
    setMessage(message);
  } finally {
    signal.removeEventListener('abort', abortSubmission);
  }
  let operation: ConfigurationMutationOperationResponse | undefined;
  const deadline = performance.now() + 12_000;
  await observeOperation({
    receipt: () => ({ clientRequestId, requestId }),
    read: async (signal) => (await fetchConfigurationMutationOperation(clientRequestId, signal)).value,
    signal,
    deadline: () => deadline,
    intervalMs: 300,
    observe: (event) => {
      if (event.kind === 'matching' &&
          (event.value.state === 'succeeded' || event.value.state === 'failed')) {
        operation = event.value;
        return true;
      }
    },
  });
  if (signal.aborted) return;
  return operation ? { operation } : { failure: 'The device did not publish a result in time. Refresh to verify the active settings.' };
}

export function useConfigurationTransaction(revision: number, onConfigurationChanged: () => void) {
  const active = useRef<AbortController>(undefined);
  const [busy, setBusy] = useState(false);
  const [feedback, setFeedback] = useState<ConfigurationFeedback>();
  useEffect(() => () => active.current?.abort(), []);

  const setMessage = (message: string) => setFeedback({ message, submittedRevision: revision });
  const submit = async (
    payload: Omit<ConfigurationMutationRequest, 'client_request_id' | 'expected_revision'>,
    success: string,
    clearSecrets: () => void,
  ) => {
    if (active.current) return;
    const controller = new AbortController();
    active.current = controller;
    setBusy(true);
    setMessage('Submitting settings…');
    try {
      const result = await submitConfiguration(controller.signal, { ...payload, expected_revision: revision },
        setMessage);
      if (!result) return;
      clearSecrets();
      const { operation } = result;
      const revisions = { submittedRevision: revision, resultingRevision: operation?.resulting_revision };
      if (operation?.state === 'succeeded') {
        setFeedback({ ...revisions, message: success });
        onConfigurationChanged();
      } else {
        setFeedback({ ...revisions, failure: operation ? configurationOperationFailureText(operation) : result.failure });
        if (operation?.status === 'revision_conflict') onConfigurationChanged();
      }
    } finally {
      active.current = undefined;
      if (!controller.signal.aborted) setBusy(false);
    }
  };

  const current = configurationFeedbackForRevision(feedback, revision);
  return { busy, submit, message: current?.message, failure: current?.failure, setMessage,
    clearResult: () => setFeedback(undefined) };
}
