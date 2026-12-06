import { describe, expect, it } from 'vitest';
import { classifyError, errorDetail, HttpError } from '../src/data/http/httpSource';
import { ContractError } from '../src/data/http/parseStatus';
import { errorNoteByKind } from '../src/components/ui';

describe('classifyError', () => {
  it('maps ContractError to contract', () => {
    expect(classifyError(new ContractError('missing "sensors"'))).toBe('contract');
    expect(classifyError(new ContractError('"water_level" must be an integer from 0 to 4'))).toBe('contract');
  });
  it('maps a non-OK HTTP status to http', () => {
    expect(classifyError(new HttpError(500))).toBe('http');
    expect(classifyError(new HttpError(404, 'Device answered HTTP 404'))).toBe('http');
    expect(classifyError(new HttpError(503))).toBe('http');
  });
  it('maps AbortError to timeout', () => {
    expect(classifyError(new DOMException('', 'AbortError'))).toBe('timeout');
  });
  it('maps invalid JSON (SyntaxError) to contract with a not-valid-JSON detail', () => {
    expect(classifyError(new SyntaxError('Unexpected token <'))).toBe('contract');
    const d = errorDetail(new SyntaxError('Unexpected token <'), 'http://device');
    expect(d.kind).toBe('contract');
    expect(d.detail).toContain('not valid JSON');
  });
  it('maps a non-Abort DOMException to unreachable', () => {
    expect(classifyError(new DOMException('denied', 'SecurityError'))).toBe('unreachable');
  });
  it('maps every other fetch failure to unreachable', () => {
    expect(classifyError(new Error('Failed to fetch'))).toBe('unreachable');
    expect(classifyError(new TypeError('Failed to fetch'))).toBe('unreachable');
    expect(classifyError(null)).toBe('unreachable');
    expect(classifyError('boom')).toBe('unreachable');
  });
});

describe('errorDetail', () => {
  it('pins the ContractError kind and detail', () => {
    expect(errorDetail(new ContractError('missing "sensors"'), 'http://device')).toEqual({
      kind: 'contract',
      detail: 'Unexpected response: missing "sensors"',
    });
  });
  it('pins the HttpError(500) kind and detail', () => {
    expect(errorDetail(new HttpError(500), 'http://device')).toEqual({
      kind: 'http',
      detail: 'Device answered HTTP 500',
    });
  });
  it('pins the AbortError kind and detail', () => {
    expect(errorDetail(new DOMException('', 'AbortError'), 'http://device')).toEqual({
      kind: 'timeout',
      detail: 'No answer within 3 s',
    });
  });
});

describe('errorNoteByKind', () => {
  it('strips the "Unexpected response:" prefix from the contract body', () => {
    const { kind, detail } = errorDetail(new ContractError('missing "sensors"'), 'http://device');
    const note = errorNoteByKind(kind, detail);
    expect(note.title).toBe('Device answered in an unexpected format');
    expect(note.body).not.toContain('Unexpected response:');
    expect(note.body).toContain('missing "sensors"');
  });
  it('uses the timeout title for timeout failures', () => {
    const { kind, detail } = errorDetail(new DOMException('', 'AbortError'), 'http://device');
    const note = errorNoteByKind(kind, detail);
    expect(note.title).toBe('The device did not answer in time');
    expect(note.body).toBe('No answer within 3 s');
  });
  it('uses the http title for HTTP failures', () => {
    const { kind, detail } = errorDetail(new HttpError(500), 'http://device');
    const note = errorNoteByKind(kind, detail);
    expect(note.title).toBe('Device answered with an error');
    expect(note.body).toBe('Device answered HTTP 500');
  });
  it('uses the unreachable title for unreachable failures', () => {
    const { kind, detail } = errorDetail(new Error('Failed to fetch'), 'http://device');
    const note = errorNoteByKind(kind, detail);
    expect(note.title).toBe('Cannot reach the device');
    expect(note.body).toBe('Cannot reach http://device. Check that this dashboard is on the same network as the device.');
  });
});
