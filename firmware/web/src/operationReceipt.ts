export interface OperationIdentity {
  client_request_id: number;
  request_id: number;
}

export interface ConfigurationFeedback {
  message?: string;
  failure?: string;
  submittedRevision: number;
  resultingRevision?: number;
}

export function configurationFeedbackForRevision(feedback: ConfigurationFeedback | undefined, revision: number) {
  return feedback?.submittedRevision === revision || feedback?.resultingRevision === revision
    ? feedback : undefined;
}

export const submissionResponseTimeoutMs = 3_000;

export const matchesOperation = (
  operation: OperationIdentity | undefined,
  clientRequestId: number,
  requestId?: number,
): operation is OperationIdentity =>
  operation?.client_request_id === clientRequestId &&
  Number.isSafeInteger(operation.request_id) && operation.request_id > 0 &&
  (requestId === undefined || operation.request_id === requestId);

export async function receiveOperationReceipt(
  clientRequestId: number,
  send: (signal: AbortSignal) => Promise<OperationIdentity>,
  controller = new AbortController(),
): Promise<number> {
  const timer = window.setTimeout(() => controller.abort(), submissionResponseTimeoutMs);
  try {
    const receipt = await send(controller.signal);
    if (!matchesOperation(receipt, clientRequestId)) throw new Error('Invalid operation receipt');
    return receipt.request_id;
  } finally {
    window.clearTimeout(timer);
  }
}
