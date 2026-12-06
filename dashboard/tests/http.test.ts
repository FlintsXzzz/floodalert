import { describe, expect, it } from 'vitest';
import { classifyError, errorDetail, HttpError } from '../src/data/http/httpSource';
import { ContractError } from '../src/data/http/parseStatus';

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
