import {
  ConfigurationMutationError, fetchConfigurationMutationOperation, mutateConfiguration,
} from './api';
import { identifierLabel } from './presentation';
import { createClientRequestId } from './clientRequestId';
import type { ConfigurationMutationOperationResponse, ConfigurationMutationRequest } from './types';

export const submissionResponseTimeoutMs = 3_000;

const configurationSubmissionFailureText = (reason: unknown) => {
  if (!(reason instanceof ConfigurationMutationError)) {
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

export const configurationOperationFailureText = (
  operation: ConfigurationMutationOperationResponse,
) => {
  switch (operation.status) {
    case 'revision_conflict':
      return 'Settings changed since this page was loaded. Refresh and review the draft.';
    case 'invalid_update':
      return 'The device rejected one or more setting values.';
    case 'apply_failed':
      return 'The device could not apply this settings generation. The previous generation remains active.';
    case 'persistence_failed_rolled_back':
      return 'The device could not save this change and restored the previous settings.';
    case 'rollback_failed':
      return 'The device could not restore the previous settings. Review diagnostics.';
    case 'none':
    case 'applied':
      return `The settings change failed (${identifierLabel(operation.status)}).`;
  }
};

const delay = (milliseconds: number) =>
  new Promise<void>((resolve) => window.setTimeout(resolve, milliseconds));

const fetchOperation = async () => {
  const controller = new AbortController();
  const timeout = window.setTimeout(() => controller.abort(), 2_000);
  try {
    return (await fetchConfigurationMutationOperation(controller.signal)).value;
  } finally {
    window.clearTimeout(timeout);
  }
};

const observeConfigurationOperation = async (
  clientRequestId: number,
  requestId?: number,
) => {
  const deadline = Date.now() + 12_000;
  while (Date.now() < deadline) {
    try {
      const operation = await fetchOperation();
      if (operation?.client_request_id === clientRequestId &&
          (requestId === undefined || operation.request_id === requestId)) {
        if (operation.state === 'succeeded' || operation.state === 'failed') return operation;
      }
    } catch {
      // A short observer failure does not imply that the station-owned transaction failed.
    }
    await delay(300);
  }
  return undefined;
};

export async function submitConfiguration(
  payload: Omit<ConfigurationMutationRequest, 'client_request_id'>,
  acceptedMessage: string,
  setMessage: (message: string) => void,
  unknownOutcome = 'The device did not publish a result in time. Refresh to verify the active settings.',
): Promise<{ operation?: ConfigurationMutationOperationResponse; failure?: string }> {
  const clientRequestId = createClientRequestId();
  const controller = new AbortController();
  const timeout = window.setTimeout(() => controller.abort(), submissionResponseTimeoutMs);
  let requestId: number | undefined;
  try {
    const receipt = await mutateConfiguration({ ...payload, client_request_id: clientRequestId }, controller.signal);
    if (receipt.client_request_id !== clientRequestId) throw new Error('Mismatched configuration receipt');
    requestId = receipt.request_id;
    setMessage(acceptedMessage);
  } catch (reason) {
    const message = configurationSubmissionFailureText(reason);
    if (reason instanceof ConfigurationMutationError) return { failure: message };
    setMessage(message);
  } finally {
    window.clearTimeout(timeout);
  }
  const operation = await observeConfigurationOperation(clientRequestId, requestId);
  return operation ? { operation } : { failure: unknownOutcome };
}
